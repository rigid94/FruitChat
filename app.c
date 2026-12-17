// app.c - FruitChat: a Twitch channel's chat on the GTA VI phone, read without an account.
// The connection (twitch/conn_tw.c) has its own thread and puts what comes into C (chat.c) under mu; this file's main
// loop (app_tick / app_event) shows it: the Chat page is a picture (draw/page.c) sent as twelve textures, of which only
// the changed ones go out. The video (video/) is a texture of its own over it. Toasts go out from a thread of their own. No name and no message is ever logged or saved.
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "phone.h"
#include "app_gen.h"
#include "bc7.h"
#include "chat.h"
#include "emoji.h"
#include "page.h"
#include "text.h"
#include "stream.h"
#include "vid.h"

enum { P_CHANNELS, P_CHAT, P_ALERTS, P_SETTINGS, P_TRENDING, PAGES };
enum { SEEN = 6, LEASTS = 6 };
static const int SEEN_TEXT[SEEN] = {1, 2, 4, 5, 6, 7}, LEAST[LEASTS] = {0, 1, 50, 100, 500, 1000};   // (0: no toast for bits)
static const char *irc_host = "irc.chat.twitch.tv", *emote_host = "static-cdn.jtvnw.net";   // (the tests have their own)
static int irc_port = 6697, emote_port = 443, use_tls = 1;

static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static chat C; static int st = TWS_OFF, joined;                // (mu) joined: it answered, for the list of channels
static char channel[TW_CHANNEL], me[TW_CHANNEL];               // (mu) "": none
static int watching, want[5] = {0, 1, 1, 1, 1}, least = 3;     // (mu) the chat is on screen; toasts by CH_*; LEAST's index
static tw_conn *conn;
static int back = P_CHANNELS;                                  // where Circle on the chat goes
static int page, size = 1, n_seen, input; static char seen[SEEN][TW_CHANNEL];
static char said[160]; static double said_until;
enum { KB_CHANNEL, KB_NAME };

static long secs(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (long)t.tv_sec; }
static void nap(int ms) { struct timespec t = {ms / 1000, (ms % 1000) * 1000000L}; nanosleep(&t, NULL); }

// ---- toasts (mu): one waiting for each kind; more of a kind meanwhile are counted into it
static struct { int kind, more; long at; char line[300]; } T[4]; static int nt; static volatile int leaving;
static void toast_put(int kind, const char *line) {
    int i = 0; while (i < nt && T[i].kind != kind) i++;
    if (i < nt) T[i].more++; else { nt++; T[i].kind = kind; T[i].more = 0; }
    T[i].at = secs(); snprintf(T[i].line, sizeof T[i].line, "%s", line);
}
static void toast_forget(int kind) { for (int i = 0; i < nt; i++) if (T[i].kind == kind || kind < 0) { memmove(T + i, T + i + 1, (size_t)(--nt - i) * sizeof T[0]); i--; } }
// For the game's own text: it has no emoji, and ~ starts one of its codes
static void plain(char *out, size_t cap, const char *s) {
    size_t n = 0;
    while (*s) {
        const char *from = s; uint32_t c = text_next(&s); size_t l = (size_t)(s - from);
        if (c >= 0x1F000 || c == 0xFE0F || c == 0x200D || c == 0xFFFD || c < ' ') continue;
        if (n + l + 1 > cap) break;
        if (c == '~') out[n++] = '-'; else { memcpy(out + n, from, l); n += l; }
    }
    out[n] = 0;
}
static void *toaster(void *arg) {                              // (phone_toast waits for the host's answer)
    (void)arg;
    while (!leaving) {
        nap(100);
        int have = 0, kind = 0, more = 0; long at = 0; static char line[300]; char where[TW_CHANNEL], head[80], body[256];
        pthread_mutex_lock(&mu);
        if (nt && watching) toast_forget(-1);
        if (nt) { have = 1; kind = T[0].kind; more = T[0].more; at = T[0].at; memcpy(line, T[0].line, sizeof line); snprintf(where, sizeof where, "%s", channel); memmove(T, T + 1, (size_t)--nt * sizeof T[0]); }
        pthread_mutex_unlock(&mu);
        if (!have || secs() - at > 60) continue;
        const char *what = kind == CH_SUB ? "Sub" : kind == CH_BITS ? "Bits" : kind == CH_RAID ? "Raid" : "Mention";
        if (more) snprintf(head, sizeof head, "%s in %s (+%d)", what, where, more); else snprintf(head, sizeof head, "%s in %s", what, where);
        plain(body, sizeof body, line);
        int r = phone_toast(head, body);
        if (r == PHONE_TOAST_LIMITED || r == PHONE_TOAST_BUSY) {   // another one is up: this one is next again
            pthread_mutex_lock(&mu);
            int i = 0; while (i < nt && T[i].kind != kind) i++;
            if (i < nt) T[i].more += more + 1;
            else if (nt < 4) { memmove(T + 1, T, (size_t)nt++ * sizeof T[0]); T[0].kind = kind; T[0].more = more; T[0].at = at; memcpy(T[0].line, line, sizeof line); }
            pthread_mutex_unlock(&mu); nap(600);
        } else if (r) phone_log("toast not shown (%d)", r);
        else nap(2000);
    }
    return NULL;
}

// ---- from the connection (its thread)
static void on_event(void *x, const tw_event *e) {
    (void)x; char line[300];
    pthread_mutex_lock(&mu);
    if (strcmp(e->channel, channel)) ;                         // (the one left a moment ago)
    else if (e->ev == TW_DELETE) { chat_delete(&C, e->id); toast_forget(CH_MENTION); }
    else if (e->ev == TW_CLEAR) { chat_clear_user(&C, e->user_id); toast_forget(CH_MENTION); }
    else {
        int kind = chat_add(&C, e, me, secs(), line, sizeof line);
        if (kind && want[kind] && !watching && (kind != CH_BITS || (least && e->bits >= LEAST[least]))) toast_put(kind, line);
    }
    pthread_mutex_unlock(&mu);
}
static void on_state(void *x, int s, const char *ch, const char *why) {
    static const char *const S[] = {"off", "connecting", "joining", "on", "no answer", "lost"};
    (void)x; (void)why; phone_log("chat: %s", S[s]);
    pthread_mutex_lock(&mu); if (!strcmp(ch, channel)) { st = s; if (s == TWS_ON) joined = 1; C.rev++; } pthread_mutex_unlock(&mu);
}

// ---- the video: open while the Chat page is on screen and the player wants it
enum { RATE = 48000, LEAD = 960, TILES = 12 };
static hls_find find_stream = tw_find_stream;                                   // where a channel's stream is. NULL: none
static int plain_http, want_video = 1, want_ads;               // want_ads: let them play
static vid *V; static char v_of[TW_CHANNEL]; static int v_shown, v_state, audio_h, volume = 60; static double pace_t, note_until; static long pace_n;
static uint8_t v_frame[BC7_BYTES];
static void video_off(void) {
    if (V) { vid_close(V); V = NULL; phone_picture(PIC_VIDEO, NULL, BC7_BYTES); if (audio_h > 0) phone_audio_pause(audio_h, 1); }
    v_shown = 0; v_of[0] = 0; pace_t = 0; phone_int(2, 0);
}
static void video_tick(double now, int on) {                   // sound at the rate it plays, which is the clock, and the picture that goes with it
    char ch[TW_CHANNEL]; pthread_mutex_lock(&mu); memcpy(ch, channel, sizeof ch); pthread_mutex_unlock(&mu);
    if (V && (!on || strcmp(ch, v_of))) video_off();
    if (!on || !ch[0] || !find_stream) return;
    if (!V) {
        hls_opt o = {.find = find_stream, .plain = plain_http, .keep_ads = want_ads, .max_h = 360, .log = phone_log};
        static double tried; if (now - tried < .5 && now >= tried) return;
        tried = now; if (!(V = vid_open(ch, &o))) return;
        memcpy(v_of, ch, sizeof v_of); v_state = VID_LOADING;
        if (audio_h <= 0) audio_h = phone_audio_open(PHONE_AUDIO_TV | PHONE_AUDIO_APP_SHOWN);
        if (audio_h > 0) phone_audio_pause(audio_h, 0);
    }
    static int16_t pcm[512 * 2];
    if (!pace_t) { pace_t = now; pace_n = 0; }
    long due = (long)((now - pace_t) * RATE) + LEAD - pace_n;
    if (due > RATE / 5 || due < -RATE) { pace_t = now; pace_n = 0; due = LEAD; }   // a hitch: count from here
    while (due >= 192) {
        int got = vid_audio(V, pcm, due > 512 ? 512 : (int)due); if (!got) { pace_t = 0; break; }
        int g = volume * volume * 256 / 10000; for (int i = 0; g < 256 && i < got * 2; i++) pcm[i] = (int16_t)(pcm[i] * g >> 8);
        if (audio_h > 0) phone_audio_write(audio_h, pcm, (unsigned)got);
        pace_n += got; due -= got;
    }
    if (vid_frame(V, v_frame)) { phone_picture(PIC_VIDEO, v_frame, BC7_BYTES); v_shown = 1; }
    int s = vid_state(V);
    if (s == VID_AD || s == VID_OFFLINE || s == VID_FAILED) v_shown = 0;        // (running dry for a moment keeps the last picture)
    v_state = s; phone_int(2, v_shown);
}
static const char *video_text(void) {
    if (!find_stream) return "Video is not available in this build";
    return !V || v_state == VID_LOADING || v_state == VID_PLAYING ? "Loading the video" : v_state == VID_AD ? "Ad blocked, the stream is back soon" : v_state == VID_OFFLINE ? "The channel is offline" : "No video right now, trying again";
}

// ---- the Chat page's picture
static const struct { int x, y, side; } TILE[TILES] = {{0, 0, 256}, {256, 0, 128}, {256, 128, 128}, {0, 256, 128}, {128, 256, 128}, {256, 256, 128}, {0, 384, 128}, {128, 384, 128}, {256, 384, 128}, {0, 512, 128}, {128, 512, 128}, {256, 512, 128}};
static int slot_of(int i) { return i ? PIC_HD0 + i - 1 : PIC_CANVAS; }
static uint8_t shot[PAGE_W * PAGE_H * 4], packed[TILES][256 * 256]; static uint64_t sent[TILES];
static int visible, armed; static unsigned drawn_rev, drawn_gen; static int drawn_rate, drawn_size; static double drawn_at; static const char *drawn_said; static char drawn_note[24];
static double cost_max; static int cost_n;
static uint64_t hash_tile(int i) {
    uint64_t h = 1469598103934665603ull;
    for (int y = 0; y < TILE[i].side; y++) { const uint32_t *r = (const uint32_t *)(const void *)(shot + ((size_t)(TILE[i].y + y) * PAGE_W + (size_t)TILE[i].x) * 4); for (int x = 0; x < TILE[i].side; x++) h = (h ^ (r[x] & 0xFFFFFF)) * 1099511628211ull; }
    return h ? h : 1;
}
static const char *state_text(int s) { return s == TWS_ON ? "Live" : s == TWS_CONNECTING ? "Connecting" : s == TWS_JOINING ? "Joining" : s == TWS_NOANSWER ? "No answer" : s == TWS_LOST ? "Reconnecting" : "Off"; }
static void paint(double now, int soon) {                      // soon: the player did something
    struct timespec a, b; unsigned gen = em_generation();
    pthread_mutex_lock(&mu);
    int rate = chat_rate(&C, secs());
    // up to five times a second; in a fast chat the new lines come in three lots a second
    const char *vs = want_video ? video_text() : NULL; char note[24] = ""; if (now < note_until) snprintf(note, sizeof note, "Volume %d", volume);
    if (vs != drawn_said || strcmp(note, drawn_note)) soon = 1;
    int due = now < drawn_at || now - drawn_at >= (soon ? .04 : rate >= 8 ? .33 : .2);
    if (!due || (!soon && C.rev == drawn_rev && gen == drawn_gen && rate == drawn_rate && size == drawn_size)) { pthread_mutex_unlock(&mu); return; }
    clock_gettime(CLOCK_MONOTONIC, &a);
    page_info p = {.channel = channel[0] ? channel : "No channel", .state = state_text(st), .good = st == TWS_ON ? 1 : st == TWS_NOANSWER || st == TWS_LOST || st == TWS_OFF ? -1 : 0, .size = size, .rate = rate, .video = want_video, .said = vs, .note = note,
        .empty = st == TWS_ON ? "No messages yet" : st == TWS_NOANSWER ? "No answer from that channel" : st == TWS_LOST ? "Connection lost, trying again" : st == TWS_OFF ? "Open a channel first" : "Connecting to Twitch"};
    page_draw(&C, &p, shot);
    drawn_rev = C.rev; drawn_gen = gen; drawn_rate = rate; drawn_size = size; drawn_at = now; drawn_said = vs; memcpy(drawn_note, note, sizeof note);
    pthread_mutex_unlock(&mu);
    for (int i = 0; i < TILES; i++) {
        uint64_t h = hash_tile(i); if (h == sent[i]) continue;
        fs_bc7_pack(shot + ((size_t)TILE[i].y * PAGE_W + (size_t)TILE[i].x) * 4, PAGE_W * 4, TILE[i].side, packed[i]);
        if (!phone_picture(slot_of(i), packed[i], (uint32_t)(TILE[i].side * TILE[i].side))) sent[i] = h;
    }
    clock_gettime(CLOCK_MONOTONIC, &b);
    double ms = (double)(b.tv_sec - a.tv_sec) * 1e3 + (double)(b.tv_nsec - a.tv_nsec) / 1e6; if (ms > cost_max) cost_max = ms;
    if (++cost_n == 100) { phone_log("page: 100 pictures, the slowest took %.1f ms", cost_max); cost_n = 0; cost_max = 0; }
}
// The controller, on the Chat page. Nothing is read until every button was let go once (the Cross that opened the page)
static uint16_t rep; static double rep_at; static int unpainted;
static void pad(double now) {
    uint16_t held = 0, pressed = 0;
    if (!phone_pad_state(&held, &pressed)) { rep = 0; return; }
    if (!armed) { if (!held) armed = 1; return; }
    uint16_t go = pressed & (PHONE_PAD_UP | PHONE_PAD_DOWN);
    if (go) { rep = go; rep_at = now + .35; }
    else if (rep && (held & rep) == rep) { if (now >= rep_at) { go = rep; rep_at = now + .06; } }
    else rep = 0;
    pthread_mutex_lock(&mu);
    if (go & PHONE_PAD_UP) { chat_pause(&C); C.scroll += page_step(size); unpainted = 1; }
    else if ((go & PHONE_PAD_DOWN) && C.paused) { C.scroll -= page_step(size); if (C.scroll <= 0) { chat_live(&C); rep = 0; } unpainted = 1; }
    if ((pressed & PHONE_PAD_CROSS) && C.paused) { chat_live(&C); unpainted = 1; }
    pthread_mutex_unlock(&mu);
    if (pressed & PHONE_PAD_TRIANGLE) { want_video = !want_video; phone_pref_set_int("video", want_video); unpainted = 1; }
    if (want_video && (pressed & (PHONE_PAD_LEFT | PHONE_PAD_RIGHT))) {
        volume += pressed & PHONE_PAD_RIGHT ? 10 : -10; volume = volume < 0 ? 0 : volume > 100 ? 100 : volume;
        phone_pref_set_int("volume", volume); note_until = now + 2; unpainted = 1;
    }
    if (pressed & PHONE_PAD_CIRCLE) phone_page(back);
}

// ---- the channels
static void say(const char *s) { snprintf(said, sizeof said, "%s", s); said_until = phone_now() + 6; }
static void seen_save(void) { char b[SEEN * TW_CHANNEL + 8] = ""; for (int i = 0; i < n_seen; i++) { strcat(b, seen[i]); strcat(b, " "); } phone_pref_set_text("channels", b); }
static void seen_add(const char *ch) {
    char c[TW_CHANNEL]; snprintf(c, sizeof c, "%s", ch);
    int i = 0; while (i < n_seen && strcmp(seen[i], c)) i++;
    if (i == n_seen && n_seen < SEEN) n_seen++;
    if (i >= SEEN) i = SEEN - 1;
    memmove(seen + 1, seen, (size_t)i * sizeof seen[0]); memcpy(seen[0], c, sizeof c); seen_save();
}
static void open_channel(const char *ch) {                     // "": leave
    pthread_mutex_lock(&mu);
    int same = !strcmp(ch, channel);
    if (!same) { snprintf(channel, sizeof channel, "%s", ch); chat_clear(&C); joined = 0; st = ch[0] ? TWS_CONNECTING : TWS_OFF; toast_forget(-1); }
    pthread_mutex_unlock(&mu);
    if (!same && conn) tw_channel(conn, ch);
    phone_pref_set_int("on", ch[0] != 0);
}
static void read_chat(const char *ch) { back = page == P_TRENDING ? P_TRENDING : P_CHANNELS; open_channel(ch); phone_page(P_CHAT); }

// ---- the most viewed streams: asked for on a thread when their page opens, unless they are fresh. Never while the list
// is on screen: rows that move under the selector open the wrong channel
enum { TRENDS = 20, TREND_FRESH_S = 60 };
static tw_live trend[TRENDS]; static int n_trend, trend_busy, trend_bad, trend_gen; static long trend_at;   // (mu)
static int trend_row;                                          // the one picked last
static void *trend_thread(void *x) {
    static tw_live got[TRENDS]; int n = tw_trending(got, TRENDS); (void)x;
    phone_log("trending: %d", n);
    pthread_mutex_lock(&mu); trend_busy = 0; trend_gen++; trend_bad = n <= 0; n_trend = n > 0 ? n : 0; if (n > 0) { memcpy(trend, got, sizeof trend); trend_at = secs(); } pthread_mutex_unlock(&mu);
    return NULL;
}
static void trend_load(void) {
    pthread_mutex_lock(&mu); int go = !trend_busy && (!n_trend || secs() - trend_at >= TREND_FRESH_S); if (go) { trend_busy = 1; trend_bad = 0; n_trend = 0; trend_row = 0; } pthread_mutex_unlock(&mu);
    if (!go) return;
    pthread_t t; if (!pthread_create(&t, NULL, trend_thread, NULL)) pthread_detach(t);
    else { pthread_mutex_lock(&mu); trend_busy = 0; trend_bad = 1; trend_gen++; pthread_mutex_unlock(&mu); }
}
static void watching_text(char *o, size_t n, int v) { if (v >= 100000) snprintf(o, n, "%dK watching", v / 1000); else if (v >= 1000) snprintf(o, n, "%d.%dK watching", v / 1000, v / 100 % 10); else snprintf(o, n, "%d watching", v); }

// ---- the other pages
static void ago(char *o, size_t n, long s) { if (s < 60) snprintf(o, n, "Just now"); else if (s < 3600) snprintf(o, n, "%ld min ago", s / 60); else snprintf(o, n, "%ld h ago", s / 3600); }
// The rows of a list page. Put there before the page opens, and never none of them while something is on its way: a page
// that opens with no row has nothing for the selector to land on, and the D-pad seems dead at first.
static void list_show(int p) {
    if (p == P_ALERTS) {
        static chat_alert al[CHAT_ALERTS]; static const char *const KIND[] = {"", "Sub", "Bits", "Raid", "Mention"};
        pthread_mutex_lock(&mu); int na = C.nalerts; memcpy(al, C.alerts, sizeof al); pthread_mutex_unlock(&mu);
        for (int i = 0; i < na; i++) { char w[40], l[160], t[200]; ago(w, sizeof w, secs() - al[i].at); plain(l, sizeof l, al[i].text); snprintf(t, sizeof t, "%s, %s", KIND[al[i].kind], w); phone_list_row(0, i, 0, l, t); }
        phone_list_count(0, na);
        static int had; if (na && !had) phone_list_focus(0, 0);   // (the first one came while the page was empty)
        had = na;
        return;
    }
    static tw_live tr[TRENDS]; static int gen; pthread_mutex_lock(&mu); int n = n_trend, bad = trend_bad, g0 = trend_gen; memcpy(tr, trend, sizeof tr); pthread_mutex_unlock(&mu);
    if (p == page) phone_text(0, bad ? "Twitch did not send the list." : n ? "The most viewed streams when you opened this page." : "Asking Twitch for the most viewed streams.");
    for (int i = 0; i < n; i++) { char w[40], l[120], g[100], t[200]; snprintf(l, sizeof l, "%d. %s", i + 1, tr[i].name); watching_text(w, sizeof w, tr[i].viewers); plain(g, sizeof g, tr[i].game); snprintf(t, sizeof t, g[0] ? "%s, %s" : "%s", w, g); phone_list_row(0, i, 0, l, t); }
    if (!n) phone_list_row(0, 0, 0, bad ? "Try Again" : "Loading...", bad ? "Press Cross to ask once more" : " ");
    phone_list_count(0, n ? n : 1);
    if (g0 != gen) { gen = g0; phone_list_focus(0, trend_row); }
}
static void list_page(int p) { if (p == P_TRENDING) trend_load(); list_show(p); phone_list_focus(0, p == P_TRENDING ? trend_row : 0); phone_page(p); }
static void show(double now) {
    char b[300]; static const char *const SZ[] = {"Small", "Medium", "Large"};
    pthread_mutex_lock(&mu);
    int s = st, na = C.nalerts, j = joined; joined = 0; char ch[TW_CHANNEL]; memcpy(ch, channel, sizeof ch);
    pthread_mutex_unlock(&mu);
    if (j && ch[0]) seen_add(ch);
    if (page == P_CHANNELS) {
        if (now < said_until) snprintf(b, sizeof b, "%s", said);
        else if (!ch[0]) snprintf(b, sizeof b, "Open a channel to read its chat.");
        else if (s == TWS_ON) snprintf(b, sizeof b, "Connected to %s.", ch);
        else if (s == TWS_NOANSWER) snprintf(b, sizeof b, "No answer from %s. Is it spelled right?", ch);
        else if (s == TWS_LOST) snprintf(b, sizeof b, "The connection to Twitch was lost. Trying again.");
        else snprintf(b, sizeof b, "Connecting to %s...", ch);
        phone_text(0, b);
        for (int i = 0; i < SEEN; i++) phone_text(SEEN_TEXT[i], i < n_seen ? seen[i] : " ");
        phone_text(8, ch[0] ? ch : " "); snprintf(b, sizeof b, "%d", na); phone_text(9, na ? b : "None");
        phone_int(0, n_seen); phone_int(1, ch[0] != 0);
    } else if (page == P_SETTINGS) {
        phone_text(0, now < said_until ? said : !phone_toasts_supported() ? "This FruitBasket does not show toasts right now." : "A toast shows while the chat is not on screen.");
        phone_text(1, want[CH_SUB] ? "On" : "Off"); phone_text(4, want[CH_RAID] ? "On" : "Off"); phone_text(5, want[CH_MENTION] ? "On" : "Off");
        if (least) snprintf(b, sizeof b, "%d or More", LEAST[least]); else snprintf(b, sizeof b, "Off");
        phone_text(2, b); phone_text(6, want_video ? "On" : "Off"); phone_text(9, want_ads ? "Off" : "On"); phone_text(7, me[0] ? me : "Not set"); phone_text(8, SZ[size]);
    } else if (page == P_ALERTS || page == P_TRENDING) list_show(page);
}

static int pref(const char *k, int or, int max) { int v = phone_pref_int(k, or); return v < 0 || v > max ? or : v; }
static void turn(int *v, const char *key, int n, int left) { pthread_mutex_lock(&mu); *v = (*v + (left ? n - 1 : 1)) % n; pthread_mutex_unlock(&mu); phone_pref_set_int(key, *v); }
void app_init(void) {
    signal(SIGPIPE, SIG_IGN);
    want[CH_SUB] = pref("subs", 1, 1); want[CH_RAID] = pref("raids", 1, 1); want[CH_MENTION] = pref("mentions", 1, 1);
    least = pref("bits_from", 3, LEASTS - 1); want_video = pref("video", 1, 1); want_ads = pref("ads", 0, 1); volume = pref("volume", 60, 100); size = pref("size", 1, PAGE_SIZES - 1);
    char b[SEEN * TW_CHANNEL + 8], c[TW_CHANNEL]; phone_pref_text("name", b, sizeof b, ""); if (!tw_channel_name(b, c)) memcpy(me, c, sizeof me);
    phone_pref_text("channels", b, sizeof b, "");
    for (char *save, *s = strtok_r(b, " ", &save); s && n_seen < SEEN; s = strtok_r(NULL, " ", &save)) if (!tw_channel_name(s, c)) memcpy(seen[n_seen++], c, sizeof c);
    tw_cb cb = {on_event, on_state, phone_log};
    if (em_start(emote_host, emote_port, use_tls, phone_log)) phone_log("no emote thread");
    if (!(conn = tw_start(irc_host, irc_port, use_tls, &cb, NULL))) phone_log("no chat thread");
    pthread_t t; if (pthread_create(&t, NULL, toaster, NULL)) phone_log("no toast thread"); else pthread_detach(t);
    if (n_seen && phone_pref_int("on", 0)) { snprintf(c, sizeof c, "%s", seen[0]); open_channel(c); }
    show(phone_now());
}
void app_stop(void) { leaving = 1; video_off(); tw_stop(conn); conn = NULL; em_stop(); }

void app_tick(double now) {
    static double t_show; int v = phone_live_picture_visible();
    if (v != visible) {
        if (v) { memset(sent, 0, sizeof sent); armed = 0; rep = 0; unpainted = 1; drawn_at = 0; }
        else for (int i = 0; i < TILES; i++) phone_picture(slot_of(i), NULL, (uint32_t)(TILE[i].side * TILE[i].side));
        if (!v) video_off();
        visible = v; pthread_mutex_lock(&mu); watching = v; if (!v) chat_live(&C); pthread_mutex_unlock(&mu);
    }
    if (v) {
        pad(now); video_tick(now, want_video);
        double before = drawn_at; paint(now, unpainted); if (drawn_at != before) unpainted = 0;
    }
    if (now - t_show >= .1 || now < t_show) { t_show = now; show(now); }
}

void app_event(int ev) {
    int left = PHONE_EV_IS_LEFT(ev); if (left) ev &= ~PHONE_EV_LEFT;
    if (ev >= PHONE_EV_PAGE(0) && ev < PHONE_EV_PAGE(PAGES)) { page = ev - PHONE_EV_PAGE(0); armed = 0; 
        if (page == P_TRENDING) { if (!n_trend) trend_load(); list_show(page); phone_list_focus(0, trend_row); }   // (back from a chat: as it was)
        else if (page == P_ALERTS) phone_list_focus(0, 0);
    }
    else if (PHONE_EV_IS_ROW(ev)) {
        char c[TW_CHANNEL] = ""; int i = PHONE_EV_ROW_OF(ev); pthread_mutex_lock(&mu); if (page == P_TRENDING && i < n_trend) memcpy(c, trend[i].login, sizeof c); pthread_mutex_unlock(&mu);
        if (c[0]) { trend_row = i; read_chat(c); }
        else if (page == P_TRENDING && !n_trend) trend_load();   // (Try Again)
    }
    else if (ev == EV_CHAT_TRENDING) list_page(P_TRENDING);
    else if (ev == EV_CHAT_OPEN) { input = KB_CHANNEL; if (phone_text_input("Twitch channel", "", 60)) say("The keyboard did not open."); }
    else if (ev == EV_CHAT_NAME) { input = KB_NAME; if (phone_text_input("Your Twitch name", me, 60)) say("The keyboard did not open."); }
    else if (ev == PHONE_EV_TEXT) {
        char t[PHONE_TEXT_MAX * 3 + 1], c[TW_CHANNEL];
        if (phone_text_input_result(t, sizeof t) != PHONE_TEXT_OK) ;
        else if (input == KB_NAME && !t[strspn(t, " ")]) { pthread_mutex_lock(&mu); me[0] = 0; pthread_mutex_unlock(&mu); phone_pref_set_text("name", ""); }
        else if (tw_channel_name(t, c)) { if (t[strspn(t, " ")]) say("A Twitch name is up to 25 letters, digits or _."); }
        else if (input == KB_NAME) { pthread_mutex_lock(&mu); memcpy(me, c, sizeof me); pthread_mutex_unlock(&mu); phone_pref_set_text("name", c); }
        else read_chat(c);
    }
    else if (ev == EV_CHAT_SHOW) { if (channel[0]) { back = P_CHANNELS; phone_page(P_CHAT); } }
    else if (ev == EV_CHAT_OFF) open_channel("");
    else if (ev >= EV_CHAT_RECENT0 && ev < EV_CHAT_RECENT0 + SEEN) { int i = ev - EV_CHAT_RECENT0; if (i < n_seen) { char c[TW_CHANNEL]; memcpy(c, seen[i], sizeof c); read_chat(c); } }
    else if (ev == EV_CHAT_ALERTS) list_page(P_ALERTS);
    else if (ev == EV_CHAT_SETTINGS) phone_page(P_SETTINGS);
    else if (ev == EV_CHAT_T_SUBS) turn(&want[CH_SUB], "subs", 2, left);
    else if (ev == EV_CHAT_T_BITS) turn(&least, "bits_from", LEASTS, left);
    else if (ev == EV_CHAT_T_RAIDS) turn(&want[CH_RAID], "raids", 2, left);
    else if (ev == EV_CHAT_T_MENTIONS) turn(&want[CH_MENTION], "mentions", 2, left);
    else if (ev == EV_CHAT_VIDEO) turn(&want_video, "video", 2, left);
    else if (ev == EV_CHAT_ADS) turn(&want_ads, "ads", 2, left);
    else if (ev == EV_CHAT_SIZE) turn(&size, "size", PAGE_SIZES, left);
    // (EV_CHAT_PAGE, Cross on the chat, comes through the controller: pad())
    show(phone_now());
}
