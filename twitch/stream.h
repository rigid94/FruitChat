// stream.h - where a channel's live video is: asked of Twitch the way its own web player does, signed out. This is not a
// documented interface and Twitch may change it any day; everything that depends on it is in stream.c.
#pragma once
#include <stddef.h>
typedef struct { const char *api; int port, tls; const char *usher; } tw_stream_at;   // the servers (the tests have their own)
extern tw_stream_at tw_stream_hosts;
// The address of the channel's master playlist into url (it holds a pass that runs out in minutes: never log or keep it).
// 0; 1: no such channel; -1: no answer, or one this can't read. (A channel that is off air gets an address that is a 404.)
int tw_find_stream(void *ctx, const char *channel, char *url, size_t n);
// tests: a JSON text's string member `key` into out, unescaped. 0, or -1: not there, cut off or too long
int tw_json_string(const char *json, const char *key, char *out, size_t n);
