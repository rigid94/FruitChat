// live.c [seconds] [channel ...]: the real Twitch, read only. Joins each channel in turn and counts what comes; fetches
// one emote. Prints counts, never a message or a name. Also what a channel that doesn't exist looks like.
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "tw.h"
static atomic_int n[16], al[8], st, bits, emotes, colors;
static void on_event(void *x, const tw_event *e) { n[e->ev]++; al[e->alert]++; bits += e->bits > 0; emotes += e->nemotes; colors += e->color >= 0; }
static void on_state(void *x, int s, const char *ch, const char *why) {
    static const char *const S[] = {"off", "connecting", "joining", "on", "no answer", "lost"}; st = s; printf("  state: %s %s\n", S[s], why);
}
static void lg(const char *f, ...) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); puts(""); }
int main(int c, char **v) {
    setvbuf(stdout, NULL, _IONBF, 0);
    int s = c > 1 ? atoi(v[1]) : 30, bad = 0; tw_cb cb = {on_event, on_state, lg};
    em_pic p = {0}; int got = 0;
    em_start("static-cdn.jtvnw.net", 443, 1, lg);
    for (int i = 0; i < 100 && !got; i++) { em_lock(); got = em_get("25", &p); em_unlock(); usleep(100000); }
    printf("emote 25: %s %d x %d\n", got ? "ok" : "FAILED", p.w, p.h); bad |= !got;
    tw_conn *t = tw_start("irc.chat.twitch.tv", 6697, 1, &cb, NULL);
    for (int i = 2; i < (c > 2 ? c : 3); i++) {
        tw_channel(t, c > 2 ? v[i] : "twitch"); printf("channel %d\n", i - 1); sleep((unsigned)s); bad |= st != TWS_ON;
        printf("  lines %d (bits %d, with a color %d, emotes %d), alerts: sub %d gift %d batch %d raid %d, notes %d, deleted %d, cleared %d\n",
               n[TW_LINE], bits, colors, emotes, al[AL_SUB], al[AL_GIFT], al[AL_GIFTS], al[AL_RAID], n[TW_NOTE], n[TW_DELETE], n[TW_CLEAR]);
    }
    puts("a channel that doesn't exist"); tw_channel(t, "zzz_no_such_chan_9981"); sleep(13); printf("  %s\n", st == TWS_NOANSWER ? "no answer, as expected" : "it answered");
    tw_stop(t); em_stop(); puts(bad ? "LIVE CHECK FAILED" : "live check passed"); return bad;
}
