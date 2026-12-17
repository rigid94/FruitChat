// page.h - the Chat page as a picture: the channel's name on top, room for the live video, the messages, a strip at the bottom.
#pragma once
#include <stdint.h>
#include "chat.h"

#define PAGE_W 384
#define PAGE_H 640
#define PAGE_SIZES 3
#define PAGE_VIDEO_Y 46
#define PAGE_VIDEO_H 203   // 16:9 on the phone: the page is stretched 2.25 x 2.4
typedef struct {
    const char *channel, *state;      // state: what the top right says
    const char *empty;                // shown while there are no messages
    int good;                         // the state's dot: 1 green, 0 amber, -1 red
    int size;                         // the text's size: 0 small, 1 medium, 2 large
    int rate;                         // lines a second
    int video;                        // 1: room for the video under the channel's name (PAGE_VIDEO_Y, _H; the layout puts it there)
    const char *said;                 // in that room while there is no picture
    const char *note;                 // the bottom right, instead of the rate ("": none)
} page_info;
// Draws it into bgrx (PAGE_W * PAGE_H * 4 bytes). Takes the emotes' lock. c->scroll is brought back to what there is.
void page_draw(chat *c, const page_info *p, uint8_t *bgrx);
int  page_step(int size);             // pixels one press of Up moves
