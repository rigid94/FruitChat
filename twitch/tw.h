// tw.h - Twitch chat, read without an account: the lines of chat taken apart (irc.c), the connection that brings them
// (conn_tw.c) and the emotes' pictures (emotes.c).
#pragma once
#include <stddef.h>
#include <stdint.h>

#define TW_TEXT   2048     // a message: 500 characters at Twitch
#define TW_EMOTES 40
#define TW_CHANNEL 26      // a channel's name: up to 25 of a-z 0-9 _

typedef struct { uint16_t from, to; char id[72]; } tw_emote;   // characters from..to (both in it) of the text are this emote

enum { TW_NONE, TW_LINE,        // somebody wrote (m)
       TW_ALERT,                // a sub, a gift, a raid (m.alert), maybe with what they wrote
       TW_NOTE,                 // anything else Twitch says in the chat (m.system)
       TW_DELETE,               // the message with m.id goes
       TW_CLEAR,                // everything m.user_id wrote goes; "" = the whole chat
       TW_JOINED,               // the channel's settings came: we are in
       TW_PING, TW_PONG, TW_WELCOME, TW_RECONNECT, TW_REFUSED };
enum { AL_NONE, AL_SUB, AL_GIFT, AL_GIFTS, AL_RAID };
enum { BADGE_OWNER = 1, BADGE_MOD = 2, BADGE_VIP = 4, BADGE_SUB = 8, BADGE_VERIFIED = 16, BADGE_STAFF = 32 };

typedef struct {
    int ev;                              // TW_*
    char channel[TW_CHANNEL];
    int alert;                           // AL_*
    char id[40], user_id[24], name[80];  // (the name as they spell it)
    char system[400];                    // Twitch's sentence about an alert or a note
    char batch[72];                      // a gift batch's mark: the same on the batch and on each gift in it
    int count, bits, badges, action;     // count: gifts in the batch, viewers of a raid. action: "/me"
    int color;                           // 0xRRGGBB, -1: none chosen
    int nemotes; tw_emote emotes[TW_EMOTES];
    char text[TW_TEXT];
} tw_event;

// A line of chat (without its line end) -> *e. Always fills e; a line that says nothing to us is TW_NONE.
void tw_parse(const char *line, tw_event *e);
// What somebody typed as a channel ("#Name", "twitch.tv/name?x", " name ") -> its name. 0, or -1: not one
int tw_channel_name(const char *typed, char out[TW_CHANNEL]);
// 1 when `name` is in the text as a word of its own, in any case, with or without @
int tw_mentions(const char *text, const char *name);

// ---- the connection: one thread, one channel at a time, until the end of the app
enum { TWS_OFF, TWS_CONNECTING, TWS_JOINING, TWS_ON, TWS_NOANSWER, TWS_LOST };
typedef struct {
    void (*event)(void *ctx, const tw_event *e);              // on the connection's thread
    void (*state)(void *ctx, int st, const char *channel, const char *why);
    void (*log)(const char *fmt, ...);                        // never gets a message or a name
} tw_cb;
typedef struct tw_conn tw_conn;
tw_conn *tw_start(const char *host, int port, int tls, const tw_cb *cb, void *ctx);
void tw_channel(tw_conn *c, const char *channel);             // read this one from now on; "": none, and disconnect
void tw_drop(tw_conn *c);                                     // tests: lose the connection
void tw_stop(tw_conn *c);                                     // ends the thread and frees it
typedef struct { int silence_ms, pong_ms, join_ms, retry_ms, retry_max_ms; } tw_times;
extern tw_times tw_time;                                      // (the tests shorten these)

// ---- emotes' pictures: fetched by a thread of their own, kept in memory only
typedef struct { int w, h; const uint8_t *rgba; } em_pic;
int  em_start(const char *host, int port, int tls, void (*log)(const char *fmt, ...));
void em_stop(void);
void em_lock(void);                      // around em_get and the use of what it gave
void em_unlock(void);
int  em_get(const char *id, em_pic *out);   // 1: here. 0: not yet (asked for now), or it has none
unsigned em_generation(void);            // moves when a picture arrived
