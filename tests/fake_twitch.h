// fake_twitch.h - Twitch on 127.0.0.1 for the tests: its chat and its emote pictures on one port, without TLS
#pragma once
typedef struct {
    int conns, pongs, pings, emotes, bad;      // connections so far; what came; bad: something Twitch wouldn't have taken
    int mute;                                  // set it: no answer to JOIN, to PING, or (2) to anything
    int refuse;                                // set it: close each new connection at once
    char channel[32];                          // where the client is now
} fake_twitch;
extern volatile fake_twitch FT;
int  ft_start(void);                           // -> the port
void ft_raw(const char *bytes, int n);         // to the client, as it is
void ft_line(const char *fmt, ...);            // with the line's end
void ft_say(const char *user, const char *tags, const char *text);   // a message in the channel. tags: "" or "a=b;"
void ft_drop(void);                            // closes the connection
void ft_stop(void);
extern char *(*ft_http)(const char *path, int *len);   // set it: what else is served (malloc's memory, NULL: not that one)
extern char ft_body[2000];                     // the last POST's
