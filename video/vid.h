// vid.h - the video of one channel: the stream (hls.h) and a player for each of its runs (player.h). The caller, on its
// main loop, takes sound at the rate it plays and the picture that goes with it.
#pragma once
#include "hls.h"
#include "player.h"
typedef struct vid vid;
vid *vid_open(const char *channel, const hls_opt *o);
void vid_close(vid *v);                        // at once: what it waits for ends on a thread of its own
int  vid_audio(vid *v, int16_t *pcm, int frames);   // player_audio
int  vid_frame(vid *v, uint8_t *bc7);               // player_frame
enum { VID_LOADING, VID_PLAYING, VID_AD, VID_OFFLINE, VID_FAILED };
int  vid_state(vid *v);                        // what is on screen now: AD once the last picture before the ad has played
int  vid_skipped(vid *v);
