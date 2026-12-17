// chat.h - the messages the app holds: the last CHAT_KEEP of the open channel, in memory only. While the player has
// scrolled up, the page shows a copy taken at that moment (a busy chat would otherwise run away under them in seconds);
// what moderators remove goes from both. Nothing here locks: app.c holds its lock.
#pragma once
#include "tw.h"

#define CHAT_KEEP   300
#define CHAT_ALERTS 20
typedef struct { tw_event e; int gone, mention; } chat_msg;
typedef struct { chat_msg m[CHAT_KEEP]; int head, n; } chat_ring;       // head: where the next one goes
typedef struct { char text[128]; long at; int kind; } chat_alert;       // at: seconds, the caller's clock
typedef struct {
    chat_ring now, held;
    int paused, fresh, scroll;             // fresh: new ones since the pause. scroll: pixels up from the newest
    unsigned rev;                          // moves with every change to what the page shows
    chat_alert alerts[CHAT_ALERTS]; int nalerts;   // newest first
    char batch[8][72]; int nbatch;         // the gift batches seen last: their single gifts are not told again
    int sec[6]; long sec_at;               // lines in each of the last seconds
} chat;

enum { CH_NOTHING, CH_SUB, CH_BITS, CH_RAID, CH_MENTION };              // what chat_add says is worth a toast
void chat_clear(chat *c);                                               // another channel
// A line, an alert or a note. me: the player's name there ("": none). now: seconds. line: the toast's text, when the
// answer isn't CH_NOTHING
int  chat_add(chat *c, const tw_event *e, const char *me, long now, char *line, size_t line_n);
void chat_delete(chat *c, const char *id);
void chat_clear_user(chat *c, const char *user_id);                     // "": everybody
void chat_pause(chat *c);
void chat_live(chat *c);
int  chat_rate(const chat *c, long now);                                // lines a second, over the last five
const chat_ring *chat_view(const chat *c);
const chat_msg *chat_at(const chat_ring *r, int i);                     // i: 0 = the newest. NULL: no more
