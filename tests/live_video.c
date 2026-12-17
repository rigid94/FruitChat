// live_video.c channel [seconds]: the real Twitch, signed out, read only: finds the channel's stream, plays it at its own
// speed and throws it away. Prints counts and states, never an address or a pass.
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "stream.h"
#include "vid.h"
static void lg(const char *f, ...) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); puts(""); }
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + t.tv_nsec / 1e9; }
static const char *const S[] = {"loading", "playing", "ad", "offline", "failed"};
static int watch(const char *ch, int s, int want) {
    hls_opt o = {.find = tw_find_stream, .max_h = 360, .log = lg}; vid *v = vid_open(ch, &o); if (!v) return 1;
    static uint8_t f[BC7_BYTES]; static int16_t pcm[1024]; double t0 = now(), first = 0; long took = 0, snd = 0; int pics = 0, st = -1;
    while (now() - t0 < s) {
        while (took < (now() - t0) * 48000) { int n = vid_audio(v, pcm, 512); if (!n) { took = (long)((now() - t0) * 48000); break; } took += n; snd += n; }
        if (vid_frame(v, f)) { if (!pics++) first = now() - t0; }
        int k = vid_state(v); if (k != st) { st = k; printf("  %5.1f s: %s\n", now() - t0, S[k]); }
        usleep(4000);
    }
    printf("  first picture after %.1f s, %d pictures, %.1f s of sound, %d ad pieces left out\n", first, pics, (double)snd / 48000, vid_skipped(v));
    vid_close(v); sleep(1); return want == VID_OFFLINE ? st != VID_OFFLINE : !pics || !snd;
}
int main(int c, char **v) {
    setvbuf(stdout, NULL, _IONBF, 0); if (c < 2) { puts("live_video channel [seconds]"); return 2; }
    int bad = watch(v[1], c > 2 ? atoi(v[2]) : 60, VID_PLAYING);
    puts("a channel that doesn't exist"); bad |= watch("zzz_no_such_chan_9981", 8, VID_OFFLINE);
    puts(bad ? "LIVE VIDEO CHECK FAILED" : "live video check passed"); return bad;
}
