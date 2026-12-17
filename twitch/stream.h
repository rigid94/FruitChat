// stream.h - where a channel's live video is, and which streams most people watch: asked of Twitch the way its own web player does, signed out. This is not a
// documented interface and Twitch may change it any day; everything that depends on it is in stream.c.
#pragma once
#include <stddef.h>
#include "tw.h"
typedef struct { const char *api; int port, tls; const char *usher; } tw_stream_at;   // the servers (the tests have their own)
extern tw_stream_at tw_stream_hosts;
// The address of the channel's master playlist into url (it holds a pass that runs out in minutes: never log or keep it).
// 0; 1: no such channel; -1: no answer, or one this can't read. (A channel that is off air gets an address that is a 404.)
int tw_find_stream(void *ctx, const char *channel, char *url, size_t n);
typedef struct { char login[TW_CHANNEL], name[64], game[96]; int viewers; } tw_live;   // name: as they spell it, when that is plain letters
// The streams with the most viewers, most first. How many (up to max), or -1: no answer, or one this can't read
int tw_trending(tw_live *out, int max);
int tw_trending_parse(const char *json, tw_live *out, int max);
// tests: a JSON text's string member `key` into out, unescaped. 0, or -1: not there, cut off or too long
int tw_json_string(const char *json, const char *key, char *out, size_t n);
