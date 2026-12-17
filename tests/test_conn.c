// test_conn.c - the connection and the emotes' thread, against a fake Twitch
#include <pthread.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "check.h"
#include "fake_twitch.h"
#include "tw.h"
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static volatile int lines, alerts, st = -1, lost, noanswer, other; static char last[300], leak[2000];
static void on_event(void *x, const tw_event *e) {
    pthread_mutex_lock(&mu); if (e->ev == TW_LINE) { lines++; snprintf(last, sizeof last, "%s", e->text); } else if (e->ev == TW_ALERT) alerts++; else other++; pthread_mutex_unlock(&mu);
}
static void on_state(void *x, int s, const char *ch, const char *why) { st = s; lost += s == TWS_LOST; noanswer += s == TWS_NOANSWER; }
static void lg(const char *f, ...) { va_list a; va_start(a, f); size_t n = strlen(leak); if (n < 1500) vsnprintf(leak + n, sizeof leak - n, f, a); va_end(a); }
static int last_is(const char *s) { pthread_mutex_lock(&mu); int r = !strcmp(last, s); pthread_mutex_unlock(&mu); return r; }
int main(void) {
    tw_time = (tw_times){.silence_ms = 400, .pong_ms = 300, .join_ms = 400, .retry_ms = 40, .retry_max_ms = 160};
    int port = ft_start(); tw_cb cb = {on_event, on_state, lg};
    tw_conn *t = tw_start("127.0.0.1", port, 0, &cb, NULL);
    WAIT(st == TWS_OFF, 1000); usleep(100000); CHECK(FT.conns == 0);           // nothing until a channel is asked for
    tw_channel(t, "first"); WAIT(st == TWS_ON, 2000); CHECK(!strcmp((char *)FT.channel, "first"));
    ft_say("Ann", "", "hello"); WAIT(last_is("hello"), 1000);
    ft_line("PING :tmi.twitch.tv"); WAIT(FT.pongs == 1, 1000);
    // a line in pieces, two in one go, one far too long, one with a zero in it, one for another channel
    ft_raw(":b!b@b PRIVMSG #fir", 19); usleep(60000); ft_raw("st :in two\r", 11); usleep(60000); ft_raw("\n", 1); WAIT(last_is("in two"), 1000);
    int l0 = lines; ft_raw(":b!b@b PRIVMSG #first :x\r\n:b!b@b PRIVMSG #first :y\r\n", 52); WAIT(lines == l0 + 2, 1000);
    { char *b = malloc(30000); memset(b, 'x', 30000); memcpy(b, ":b!b@b PRIVMSG #first :", 23); memcpy(b + 29998, "\r\n", 2); l0 = lines; ft_raw(b, 30000); ft_say("Ann", "", "after"); WAIT(last_is("after"), 1000); CHECK(lines == l0 + 1); free(b); }
    l0 = lines; ft_raw(":b!b@b PRIVMSG #first :a\0b\r\n", 28); ft_line(":b!b@b PRIVMSG #else :no"); ft_say("Ann", "", "end"); WAIT(last_is("end"), 1000); CHECK(lines == l0 + 1);
    // another channel: the same connection
    tw_channel(t, "second"); WAIT(!strcmp((char *)FT.channel, "second") && st == TWS_ON, 2000); CHECK(FT.conns == 1 && !FT.bad);
    ft_line(":b!b@b PRIVMSG #first :late"); ft_say("Ann", "", "here"); WAIT(last_is("here"), 1000);
    // quiet: it asks, is answered, stays. Then no answers: it comes back by itself, into the same channel
    WAIT(FT.pings >= 2, 3000); CHECK(FT.conns == 1 && st == TWS_ON);
    FT.mute = 1; WAIT(FT.conns >= 2, 3000); CHECK(lost >= 1); FT.mute = 0; tw_drop(t); WAIT(FT.conns >= 3 && st == TWS_ON, 4000); CHECK(!strcmp((char *)FT.channel, "second"));
    int c0 = FT.conns; ft_line(":tmi.twitch.tv RECONNECT"); WAIT(FT.conns > c0 && st == TWS_ON, 3000);
    c0 = FT.conns; ft_drop(); WAIT(FT.conns > c0 && st == TWS_ON, 3000);
    ft_line(":tmi.twitch.tv NOTICE * :Improperly formatted auth"); c0 = FT.conns; WAIT(FT.conns > c0 && st == TWS_ON, 3000);
    // nobody there for a while: growing waits, not a storm
    lost = 0; FT.refuse = 1; ft_drop(); usleep(1200000); CHECK(lost >= 4 && lost <= 14); FT.refuse = 0; WAIT(st == TWS_ON, 3000);
    // a channel that doesn't answer
    FT.mute = 1; noanswer = 0; tw_channel(t, "nobody"); WAIT(noanswer == 1, 2000); FT.mute = 0;
    tw_channel(t, "third"); WAIT(st == TWS_ON && !strcmp((char *)FT.channel, "third"), 4000);
    // a flood: 6000 lines, a minute of a hundred a second, none lost
    l0 = lines; for (int i = 0; i < 6000; i++) ft_say("Ann", "color=#112233;emotes=25:0-4;", "Kappa so fast"); WAIT(lines == l0 + 6000, 10000);
    tw_channel(t, ""); WAIT(st == TWS_OFF && !FT.channel[0], 2000);
    c0 = FT.conns; usleep(200000); CHECK(FT.conns == c0);
    tw_channel(t, "fourth"); WAIT(st == TWS_ON, 2000); tw_stop(t);
    // the emotes
    em_pic p; int got = 0; CHECK(!em_start("127.0.0.1", port, 0, lg));
    em_lock(); CHECK(!em_get("25", &p)); em_get("none", &p); em_get("wide", &p); em_unlock();
    for (int i = 0; i < 400 && !got; i++) { usleep(5000); em_lock(); got = em_get("25", &p) && em_get("wide", &p); em_unlock(); }
    CHECK(got && p.w == 84 && p.h == 28 && em_generation() == 2);
    WAIT(FT.emotes == 3, 2000); em_lock(); CHECK(!em_get("none", &p)); em_unlock(); usleep(100000); CHECK(FT.emotes == 3);   // (one it doesn't have isn't asked for again)
    for (int i = 0; i < 400; i++) { char id[20]; snprintf(id, sizeof id, "n%d", i); em_lock(); em_get(id, &p); em_unlock(); }
    usleep(300000); em_stop(); CHECK(em_generation() > 2);
    CHECK(!strstr(leak, "hello") && !strstr(leak, "Ann") && !strstr(leak, "second"));   // the log has no names and no messages
    CHECK(!FT.bad); ft_stop();
    return done();
}
