// hls.h - a live HLS stream, read as it is broadcast: a thread follows the playlist, fetches the pieces (MPEG-TS) and
// hands them out in order to two readers (the player's picture and its sound read the same bytes, each at its own pace).
// The ad filter: pieces the playlist marks as ads are never fetched, so nothing of them can be shown.
#pragma once
#include <stddef.h>
#include <stdint.h>

typedef struct hls hls;
enum { HLS_LOADING, HLS_PLAYING, HLS_AD, HLS_OFFLINE, HLS_FAILED };   // AD: an ad runs, the stream goes on after it
// Where the stream's master playlist is: the address into url. 0; 1: the channel isn't live; < 0: no answer. Called on
// the stream's thread, again after a failure
typedef int (*hls_find)(void *ctx, const char *channel, char *url, size_t n);
typedef struct { hls_find find; void *ctx; int plain, keep_ads, max_h; void (*log)(const char *fmt, ...); } hls_opt;
// plain: http:// addresses are taken too (tests). max_h: the tallest picture wanted. log never gets an address or a name

hls *hls_open(const char *channel, const hls_opt *o);
void hls_close(hls *h);                         // (waits for a request under way: not on the main loop)
int  hls_state(hls *h);
int  hls_skipped(hls *h);                       // ad pieces left out so far
// The stream comes in runs: a new one after ads or a gap, because the clock inside it jumps there. The number of the run
// that follows `after` and has something to read; 0: none yet
int  hls_run(hls *h, int after);
// For the player: the bytes of run `run` in order. which: 0 picture, 1 sound. > 0: bytes, 0: nothing yet, < 0: it ended
int  hls_read(hls *h, int run, int which, uint8_t *buf, int len);

// ---- the playlists (hls.c; tests)
typedef struct { char url[4096]; int height, kbit; } hls_variant;
int  hls_pick(const char *master, int max_h, hls_variant *out);   // 0, or -1: nothing playable in it
typedef struct { long seq; double at, dur; int ad, gap; const char *url; int url_n; } hls_piece;   // gap: a jump before it
typedef struct { hls_piece p[64]; int n, ended, ads; double target; } hls_list;   // ads: it has ad marks. The last 64 pieces
void hls_parse(const char *text, hls_list *l);
