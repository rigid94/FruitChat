// conn_tw.c - the thread that stays in a Twitch chat: connects without an account (a "justinfan" name, read only),
// joins, answers pings, notices a dead connection and comes back after growing waits. See tw.h.
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "net.h"
#include "tw.h"

tw_times tw_time = {.silence_ms = 120000, .pong_ms = 15000, .join_ms = 10000, .retry_ms = 1000, .retry_max_ms = 60000};
#define LINE_CAP 20000                  // tags are up to 8191 bytes, the rest 512

struct tw_conn {
    char host[80]; int port, tls; tw_cb cb; void *ctx;
    pthread_t th; pthread_mutex_t mu; pthread_cond_t cv;
    char want[TW_CHANNEL]; unsigned turn; int stop, drop;      // (mu) turn: bumped by each tw_channel
    char in[LINE_CAP]; size_t n; int skipping;                 // the line coming in; skipping: too long, to its end
    tw_event ev;
};

static int64_t ms_now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000; }
static unsigned look(tw_conn *c, char want[TW_CHANNEL], int *stop, int *drop) {
    pthread_mutex_lock(&c->mu);
    unsigned t = c->turn; memcpy(want, c->want, TW_CHANNEL); *stop = c->stop; *drop = c->drop; c->drop = 0;
    pthread_mutex_unlock(&c->mu);
    return t;
}
static void rest(tw_conn *c, unsigned turn, int ms) {          // sleep, unless the channel changes or the app ends
    struct timespec t; clock_gettime(CLOCK_REALTIME, &t);
    t.tv_sec += ms / 1000; t.tv_nsec += (long)(ms % 1000) * 1000000L; if (t.tv_nsec >= 1000000000L) { t.tv_sec++; t.tv_nsec -= 1000000000L; }
    pthread_mutex_lock(&c->mu);
    while (!c->stop && c->turn == turn) if (pthread_cond_timedwait(&c->cv, &c->mu, &t)) break;
    pthread_mutex_unlock(&c->mu);
}
static int say(nconn *s, const char *a, const char *b) {
    char l[700]; int n = snprintf(l, sizeof l, "%s%s\r\n", a, b);
    return n < (int)sizeof l ? net_write(s, l, (size_t)n) : NET_ETOOBIG;
}

// One connection, until it ends or isn't wanted. *joined: a channel answered. Returns NET_* (NET_OK: not wanted any more)
static int session(tw_conn *c, int *joined, char *why, size_t why_n) {
    char want[TW_CHANNEL], in[TW_CHANNEL] = ""; int stop, drop, e = NET_OK;
    unsigned turn = look(c, want, &stop, &drop);
    if (stop || !want[0]) return NET_OK;
    c->cb.state(c->ctx, TWS_CONNECTING, want, "");
    nconn *s = net_open(c->host, c->port, c->tls, 15000, &e, why, why_n);
    if (!s) return e;
    tw_event *ev = &c->ev;
    unsigned r = 0; net_random(&r, sizeof r);
    char nick[24]; snprintf(nick, sizeof nick, "justinfan%u", 10000 + r % 80000);
    c->n = 0; c->skipping = 0;
    if ((e = say(s, "CAP REQ :twitch.tv/tags twitch.tv/commands", "")) == NET_OK) e = say(s, "NICK ", nick);
    int64_t heard = ms_now(), asked = 0, join_at = 0; int welcome = 0, answered = 0;
    char buf[8192];
    while (e == NET_OK) {
        unsigned t2 = look(c, want, &stop, &drop);
        if (stop || !want[0]) break;
        if (drop) { e = NET_CLOSED; snprintf(why, why_n, "dropped"); break; }
        if (welcome && (t2 != turn || !in[0])) {              // into the chat that's wanted, out of the one before
            turn = t2;
            if (strcmp(in, want)) {
                if (in[0]) e = say(s, "PART #", in);
                if (e == NET_OK) e = say(s, "JOIN #", want);
                if (e != NET_OK) break;
                strcpy(in, want); answered = 0; join_at = ms_now();
                c->cb.state(c->ctx, TWS_JOINING, in, "");
            } else c->cb.state(c->ctx, answered ? TWS_ON : TWS_JOINING, in, "");
        }
        int k = net_read(s, buf, sizeof buf, 100);
        int64_t now = ms_now();
        if (in[0] && !answered && join_at && now - join_at > tw_time.join_ms) { join_at = 0; c->cb.state(c->ctx, TWS_NOANSWER, in, ""); }
        if (k == NET_TIMEOUT) {
            if (!welcome && now - heard > tw_time.pong_ms) { e = NET_TIMEOUT; snprintf(why, why_n, "no welcome"); }
            else if (asked && now - asked > tw_time.pong_ms) { e = NET_TIMEOUT; snprintf(why, why_n, "the chat went silent"); }
            else if (!asked && now - heard > tw_time.silence_ms) { asked = now; e = say(s, "PING :fruitchat", ""); }
            continue;
        }
        if (k <= 0) { e = k ? k : NET_EIO; if (net_why(s)[0]) snprintf(why, why_n, "%s", net_why(s)); break; }
        heard = now; asked = 0;
        for (int i = 0; i < k && e == NET_OK; i++) {
            if (buf[i] != '\n') { if (c->n + 1 < sizeof c->in) c->in[c->n++] = buf[i]; else c->skipping = 1; continue; }
            int bad = c->skipping; size_t l = c->n; c->n = 0; c->skipping = 0;
            if (bad) { c->cb.log("chat: a line over %d bytes, skipped", LINE_CAP); continue; }
            while (l && c->in[l - 1] == '\r') l--;
            c->in[l] = 0; if (strlen(c->in) != l) continue;   // (a zero byte in it: not chat)
            tw_parse(c->in, ev);
            switch (ev->ev) {
            case TW_NONE: case TW_PONG: break;
            case TW_PING: ev->text[500] = 0; e = say(s, "PONG :", ev->text); break;
            case TW_WELCOME: welcome = 1; break;
            case TW_RECONNECT: e = NET_CLOSED; snprintf(why, why_n, "Twitch asked to reconnect"); break;
            case TW_REFUSED: e = NET_EPROTO; snprintf(why, why_n, "Twitch refused the connection"); break;
            case TW_JOINED:
                if (!strcmp(ev->channel, in) && !answered) { answered = *joined = 1; c->cb.state(c->ctx, TWS_ON, in, ""); }
                break;
            default: if (!strcmp(ev->channel, in)) c->cb.event(c->ctx, ev);   // (what still comes from the chat left isn't shown)
            }
        }
    }
    net_close(s);
    return e;
}

static void *run(void *arg) {
    tw_conn *c = arg; int wait = 0;
    for (;;) {
        char want[TW_CHANNEL], why[200] = ""; int stop, drop, joined = 0;
        unsigned turn = look(c, want, &stop, &drop);
        if (stop) break;
        if (!want[0]) { c->cb.state(c->ctx, TWS_OFF, "", ""); wait = 0; rest(c, turn, 3600 * 1000); continue; }
        int e = session(c, &joined, why, sizeof why);
        if (e == NET_OK) { wait = 0; continue; }
        if (joined) wait = 0;
        wait = wait ? wait * 2 : tw_time.retry_ms; if (wait > tw_time.retry_max_ms) wait = tw_time.retry_max_ms;
        c->cb.log("chat: lost (%s%s%s), again in %d ms", net_strerror(e), why[0] ? ": " : "", why, wait);
        turn = look(c, want, &stop, &drop);
        if (!stop && want[0]) c->cb.state(c->ctx, TWS_LOST, want, why[0] ? why : net_strerror(e));
        unsigned r = 0; net_random(&r, sizeof r);
        rest(c, turn, wait + (int)(r % (unsigned)(wait / 4 + 1)));
    }
    return NULL;
}

tw_conn *tw_start(const char *host, int port, int tls, const tw_cb *cb, void *ctx) {
    tw_conn *c = calloc(1, sizeof *c); if (!c) return NULL;
    snprintf(c->host, sizeof c->host, "%s", host); c->port = port; c->tls = tls; c->cb = *cb; c->ctx = ctx;
    pthread_mutex_init(&c->mu, NULL); pthread_cond_init(&c->cv, NULL);
    pthread_attr_t at; pthread_attr_init(&at); pthread_attr_setstacksize(&at, 1024 * 1024);
    int r = pthread_create(&c->th, &at, run, c); pthread_attr_destroy(&at);
    if (r) { free(c); return NULL; }
    return c;
}
void tw_channel(tw_conn *c, const char *channel) {
    pthread_mutex_lock(&c->mu); snprintf(c->want, sizeof c->want, "%s", channel); c->turn++; pthread_cond_broadcast(&c->cv); pthread_mutex_unlock(&c->mu);
}
void tw_drop(tw_conn *c) { pthread_mutex_lock(&c->mu); c->drop = 1; pthread_mutex_unlock(&c->mu); }
void tw_stop(tw_conn *c) {
    if (!c) return;
    pthread_mutex_lock(&c->mu); c->stop = 1; pthread_cond_broadcast(&c->cv); pthread_mutex_unlock(&c->mu);
    pthread_join(c->th, NULL); pthread_mutex_destroy(&c->mu); pthread_cond_destroy(&c->cv); free(c);
}
