// test_app.c [folder] - the app on FruitBasket's desktop phone, against the fake Twitch. The controller, the toasts and
// "the chat is on screen" are played here. With a folder: what the Chat page's textures hold, for tools/shots.py
#include <stdlib.h>
#include "phone.h"
#include "check.h"
#include "broadcast.h"
static uint16_t t_held, t_pressed; static int on_chat, t_page = -1;
static int test_pad(uint16_t *h, uint16_t *p) { if (!on_chat) return 0; *h = t_held; *p = t_pressed; t_pressed = 0; return 1; }
static int test_visible(void) { return on_chat; }
static void test_page(int n) { t_page = n; }
static struct { char head[100], body[300]; } toasts[32]; static volatile int ntoast, toast_rc;
static int test_toast(const char *h, const char *b) { if (toast_rc) return toast_rc; if (ntoast < 32) { snprintf(toasts[ntoast].head, 100, "%s", h); snprintf(toasts[ntoast].body, 300, "%s", b); ntoast++; } return 0; }
static int test_toasts(void) { return 1; }
#define phone_pad_state test_pad
#define phone_live_picture_visible test_visible
#define phone_page test_page
#define phone_toast test_toast
#define phone_toasts_supported test_toasts
#include "../app.c"
#include "phone_desktop.h"
static const struct desktop_screen *S; static const char *dir;
static void run(int ms) { for (; ms > 0; ms -= 20) { desktop_advance(20); usleep(4000); } }
#define UNTIL(x) do { for (int w_ = 0; w_ < 1200 && !(x); w_++) run(20); CHECK(x); } while (0)
static void turned(void) { if (t_page >= 0) { int p = t_page; t_page = -1; on_chat = p == P_CHAT; desktop_event(PHONE_EV_PAGE(p)); run(100); } }   // the host puts the page on
static void press(uint16_t b) { t_pressed = t_held = b; run(40); t_held = 0; run(40); turned(); }
static void go(int ev) { desktop_event(ev); turned(); run(60); }
static int text(int i, const char *s) { return !strcmp(S->texts[i], s); }
static void type(int ev, const char *s) { desktop_event(ev); CHECK(desktop_keyboard() != NULL); desktop_keyboard_finish(s ? PHONE_TEXT_OK : PHONE_TEXT_CANCELLED, s); turned(); run(60); }
static void shoot(const char *name) {       // the textures as the phone got them, put back together
    static uint8_t out[PAGE_W * PAGE_H * 4], rgb[256 * 256 * 3]; int bad = 0, off = 0;
    for (int i = 0; i < TILES; i++) {
        const uint8_t *d = S->pictures[slot_of(i)].data; int n = TILE[i].side; CHECK(d && S->pictures[slot_of(i)].size == (uint32_t)(n * n)); if (!d) return;
        for (int k = 0; k < n * n; k += 16) bad += (d[k] & 0x7F) != 0x40;       // mode 6 only: the host drops others
        fs_bc7_unpack(d, n, rgb);
        for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) for (int c = 0; c < 3; c++) { int v = rgb[(y * n + x) * 3 + c]; size_t at = ((size_t)(TILE[i].y + y) * PAGE_W + (size_t)(TILE[i].x + x)) * 4 + 2 - (size_t)c; out[at] = (uint8_t)v; off += abs(v - shot[at]) > 60; }
    }
    CHECK(!bad); CHECK(off < 400);           // the phone has the page as it was last drawn
    if (dir) { char f[300]; snprintf(f, sizeof f, "%s/%s.bgrx", dir, name); FILE *o = fopen(f, "wb"); if (o) { fwrite(out, 1, sizeof out, o); fclose(o); } }
}
static void video_shot(const char *name) {     // the page with the video over it, as the layout puts them
    shoot(name); static uint8_t rgb[256 * 256 * 3]; const uint8_t *d = S->pictures[PIC_VIDEO].data; CHECK(d); if (!d) return; int bad = 0; for (int k = 0; k < BC7_BYTES; k += 16) bad += (d[k] & 0x7F) != 0x40; CHECK(!bad);
    if (!dir) return;
    fs_bc7_unpack(d, 256, rgb); char f[300]; snprintf(f, sizeof f, "%s/%s.bgrx", dir, name); FILE *o = fopen(f, "r+b"); if (!o) return;
    for (int y = 0; y < PAGE_VIDEO_H; y++) { uint8_t l[PAGE_W * 4]; for (int x = 0; x < PAGE_W; x++) for (int c = 0; c < 4; c++) l[x * 4 + c] = c == 3 ? 255 : rgb[((y * 256 / PAGE_VIDEO_H) * 256 + x * 256 / PAGE_W) * 3 + 2 - c]; fseek(o, (long)(PAGE_VIDEO_Y + y) * PAGE_W * 4, SEEK_SET); fwrite(l, 1, sizeof l, o); }
    fclose(o);
}
static int kept(void) { pthread_mutex_lock(&mu); int n = C.now.n; pthread_mutex_unlock(&mu); return n; }
static void talk(int n) {
    static const char *const W[] = {"Lumen_Fox", "bolt", "quietstorm", "marisol", "Harbor_Mod", "ferro"}, *const T_[] = {"that landing was clean", "no way \xF0\x9F\x98\x82", "Kappa did you see the plane", "first time here, hello from Lisbon", "keep it friendly please", "the radio in this game is so good"},
        *const G[] = {"color=#FF69B4;badges=subscriber/3;", "", "color=#1E90FF;emotes=25:0-4;", "color=#FFD700;badges=vip/1;", "color=#00FF7F;badges=moderator/1;", "color=#8A2BE2;"};
    for (int i = 0; i < n; i++) ft_say(W[i % 6], G[i % 6], T_[i % 6]);
}
int main(int c, char **v) {
    dir = c > 1 ? v[1] : NULL; tw_time.retry_ms = 100;
    irc_host = emote_host = "127.0.0.1"; irc_port = emote_port = ft_start(); use_tls = 0; find_stream = NULL; static char us[60]; snprintf(us, sizeof us, "http://127.0.0.1:%d", irc_port); tw_stream_hosts = (tw_stream_at){"127.0.0.1", irc_port, 0, us};
    desktop_caps(~0u); desktop_start(); desktop_phone(1, 1, 1); S = desktop_screen(); desktop_event(PHONE_EV_PAGE(P_CHANNELS)); run(300); CHECK(want_video && !want_ads); want_video = 0;   // (the chat alone first)
    // ---- nothing open
    CHECK(text(0, "Open a channel to read its chat.") && S->ints[0] == 0 && S->ints[1] == 0 && text(9, "None") && FT.conns == 0);
    type(EV_CHAT_OPEN, NULL); CHECK(!on_chat && FT.conns == 0);
    type(EV_CHAT_OPEN, "not a name!"); CHECK(!on_chat && !strncmp(S->texts[0], "A Twitch name", 13));
    // ---- open one
    type(EV_CHAT_OPEN, " twitch.tv/Pixel_Harbor "); CHECK(on_chat); UNTIL(!strcmp((char *)FT.channel, "pixel_harbor") && st == TWS_ON);
    talk(8); UNTIL(kept() == 8); ft_line("@msg-id=resub;display-name=TidePool;user-id=9;id=r1;color=#8A2BE2;badges=subscriber/12;system-msg=TidePool\\ssubscribed\\sat\\sTier\\s1.\\sThey've\\ssubscribed\\sfor\\s14\\smonths! :tmi.twitch.tv USERNOTICE #pixel_harbor :a year already \xF0\x9F\x8E\x89");
    ft_say("Kestrel", "color=#FF4500;bits=500;", "Cheer500 take my money"); UNTIL(kept() == 10); UNTIL(FT.emotes == 1); run(600); shoot("app_live");
    CHECK(ntoast == 0);                       // not while the chat is on screen
    // ---- the same page again: nothing is sent. One new line: only some of the textures
    { uint64_t was[TILES]; memcpy(was, sent, sizeof was); run(500); CHECK(!memcmp(was, sent, sizeof was)); double d = drawn_at; run(500); CHECK(d == drawn_at); CHECK(sent[0] == was[0]); }
    // ---- scroll: Up pauses, new lines are counted, Cross goes back
    talk(40); UNTIL(kept() == 50); run(400); press(PHONE_PAD_UP); press(PHONE_PAD_UP); CHECK(C.paused && C.scroll == 2 * page_step(size));
    talk(5); UNTIL(C.fresh == 5); run(300); shoot("app_paused"); press(PHONE_PAD_CROSS); CHECK(!C.paused);
    press(PHONE_PAD_UP); press(PHONE_PAD_DOWN); CHECK(!C.paused);
    t_held = t_pressed = PHONE_PAD_UP; run(1500); CHECK(C.scroll > 8 * page_step(size)); t_held = 0; run(40); for (int i = 0; i < 100; i++) press(PHONE_PAD_UP); { int top = C.scroll; press(PHONE_PAD_UP); CHECK(C.scroll == top || C.scroll == top + page_step(size)); run(200); } press(PHONE_PAD_CROSS);
    // ---- a fast chat: every line kept, few repaints
    { int n0 = cost_n, k = 0; for (int i = 0; i < 50; i++) { talk(6); k += 6; run(40); } UNTIL(kept() == CHAT_KEEP); int d = (cost_n - n0 + 100) % 100; printf("fast: %d lines, %d pictures, the slowest %.1f ms (checks on)\n", k, d, cost_max); CHECK(d <= 14); run(400); shoot("app_fast"); }
    // ---- back to Channels: it stays connected, and alerts come as toasts
    press(PHONE_PAD_CIRCLE); CHECK(!on_chat && page == P_CHANNELS); run(200);
    CHECK(text(0, "Connected to pixel_harbor.") && text(1, "pixel_harbor") && S->ints[0] == 1 && S->ints[1] == 1 && text(8, "pixel_harbor") && text(9, "2"));
    ft_line("@msg-id=raid;display-name=Saltmarsh;msg-param-viewerCount=212;system-msg=212\\sraiders\\sfrom\\sSaltmarsh\\shave\\sjoined! :tmi.twitch.tv USERNOTICE #pixel_harbor");
    WAIT(ntoast == 1, 3000); CHECK(!strcmp(toasts[0].head, "Raid in pixel_harbor") && !strcmp(toasts[0].body, "212 raiders from Saltmarsh have joined!"));
    ft_say("small", "bits=5;", "Cheer5"); talk(3); usleep(300000); CHECK(ntoast == 1);   // (fewer than the smallest: no toast)
    // a gift batch and its gifts: one toast. A busy host: later, not lost
    toast_rc = PHONE_TOAST_LIMITED; ft_line("@msg-id=submysterygift;display-name=Bo;msg-param-community-gift-id=5;system-msg=Bo\\sis\\sgifting\\s5\\ssubs! :t USERNOTICE #pixel_harbor");
    for (int i = 0; i < 5; i++) ft_line("@msg-id=subgift;display-name=Bo;msg-param-community-gift-id=5;system-msg=Bo\\sgifted\\sone :t USERNOTICE #pixel_harbor");
    usleep(2500000); CHECK(ntoast == 1); toast_rc = 0; WAIT(ntoast == 2, 3000); CHECK(!strcmp(toasts[1].head, "Sub in pixel_harbor") && !strcmp(toasts[1].body, "Bo is gifting 5 subs!"));
    // ---- settings: a name, then mentions; subs off
    go(EV_CHAT_SETTINGS); CHECK(page == P_SETTINGS && text(1, "On") && text(2, "100 or More") && text(6, "Off") && text(9, "On") && text(7, "Not set") && text(8, "Medium"));
    type(EV_CHAT_NAME, "NightOwl"); CHECK(text(7, "nightowl")); go(EV_CHAT_T_SUBS); CHECK(text(1, "Off")); go(EV_CHAT_T_BITS | PHONE_EV_LEFT); CHECK(text(2, "50 or More")); go(EV_CHAT_SIZE); CHECK(text(8, "Large"));
    usleep(2100000); ft_line("@msg-id=sub;display-name=No;system-msg=No\\ssubscribed :t USERNOTICE #pixel_harbor"); ft_say("ferro", "id=mm1;", "@NightOwl look ~here~ \xF0\x9F\x98\x82");
    WAIT(ntoast == 3, 4000); CHECK(!strcmp(toasts[2].head, "Mention in pixel_harbor") && !strcmp(toasts[2].body, "ferro: @NightOwl look -here- "));
    // a mention a moderator removed before its toast: no toast
    toast_rc = PHONE_TOAST_BUSY; ft_say("troll", "id=mm2;", "nightowl bad words"); usleep(300000); ft_line("@target-msg-id=mm2 :t CLEARMSG #pixel_harbor :x"); usleep(1200000); toast_rc = 0; usleep(1500000); CHECK(ntoast == 3);
    // ---- the alerts
    page = P_CHANNELS; go(EV_CHAT_ALERTS); run(200); CHECK(page == P_ALERTS && S->row_count == 8 && !strcmp(S->rows[0].title, "troll mentioned you") && !strncmp(S->rows[0].subtitle, "Mention, Just now", 17));
    for (int i = 0; i < 4; i++) CHECK(!strstr(S->rows[i].title, "bad words"));
    // ---- the connection goes and comes back; another channel; one that doesn't answer; a recent one; off
    desktop_event(PHONE_EV_PAGE(P_CHANNELS)); { int n = FT.conns; ft_drop(); UNTIL(FT.conns > n && st == TWS_ON); } CHECK(kept() > 0);
    type(EV_CHAT_OPEN, "lumen_fox"); UNTIL(st == TWS_ON && !strcmp((char *)FT.channel, "lumen_fox")); CHECK(kept() == 0 && C.nalerts == 0); run(300); shoot("app_new"); press(PHONE_PAD_CIRCLE);
    CHECK(text(1, "lumen_fox") && text(2, "pixel_harbor") && S->ints[0] == 2);
    tw_time.join_ms = 300; FT.mute = 1; type(EV_CHAT_OPEN, "no_such_one"); UNTIL(st == TWS_NOANSWER); run(300); shoot("app_noanswer"); press(PHONE_PAD_CIRCLE); CHECK(!strcmp(S->texts[0], "No answer from no_such_one. Is it spelled right?") && S->ints[0] == 2); FT.mute = 0;
    go(EV_CHAT_RECENT1); UNTIL(st == TWS_ON && !strcmp((char *)FT.channel, "pixel_harbor") && on_chat); press(PHONE_PAD_CIRCLE); CHECK(text(1, "pixel_harbor"));
    // the Cross that opened the page, still held, does nothing
    t_held = PHONE_PAD_UP; t_pressed = PHONE_PAD_UP; desktop_event(EV_CHAT_SHOW); turned(); run(300); CHECK(on_chat && !C.paused); t_held = 0; run(60); press(PHONE_PAD_CIRCLE);
    // ---- the video: Triangle puts it on, the ad is left out, Left and Right are its volume, Triangle puts it away
    find_stream = bc_find; plain_http = 1; bc_start(irc_port); bc_ms = 420; bc_ad_from = 12; bc_ad_n = 4; FT.emotes = 0;
    go(EV_CHAT_SHOW); CHECK(on_chat && !V); talk(6); press(PHONE_PAD_TRIANGLE); CHECK(want_video && V); run(40); shoot("video_loading");
    UNTIL(S->ints[2] == 1 && S->pictures[PIC_VIDEO].data); run(1500); video_shot("video_on"); press(PHONE_PAD_LEFT); CHECK(volume == 50); run(200); CHECK(!strcmp(drawn_note, "Volume 50"));
    for (int i = 0; i < 1600 && v_state != VID_AD; i++) run(20);
    CHECK(v_state == VID_AD && S->ints[2] == 0); run(300); shoot("video_ad"); for (int i = 0; i < 1600 && v_state != VID_PLAYING; i++) run(20);
    CHECK(v_state == VID_PLAYING && S->ints[2] == 1 && bc_ad_fetched == 0);
    press(PHONE_PAD_CIRCLE); run(60); CHECK(!V && S->ints[2] == 0); go(EV_CHAT_SHOW); CHECK(V != NULL); press(PHONE_PAD_TRIANGLE); CHECK(!V && !want_video && S->ints[2] == 0); run(300); shoot("video_off"); press(PHONE_PAD_CIRCLE);
    // ---- trending: the list, a pick, Circle back to it, fresh ones aren't asked for again, no answer
    bc_gone = 1; page = P_CHANNELS; go(EV_CHAT_TRENDING); UNTIL(!trend_busy); run(200); CHECK(page == P_TRENDING && S->row_count == 1 && !strcmp(S->rows[0].title, "Try Again") && S->row_focus == 0); bc_gone = 0; go(PHONE_EV_ROW(0)); UNTIL(S->row_count == 3); n_trend = 0;
    desktop_event(PHONE_EV_PAGE(P_CHANNELS)); run(100); phone_list_count(0, 0); phone_list_focus(0, 7); desktop_event(EV_CHAT_TRENDING); CHECK(page == P_CHANNELS && S->row_count == 1 && !strcmp(S->rows[0].title, "Loading...") && S->row_focus == 0);   // (a row is there before the page is)
    phone_list_focus(0, 7); turned(); CHECK(S->row_focus == 0); phone_list_focus(0, 7); UNTIL(S->row_count == 3); CHECK(S->row_focus == 0); CHECK(!strcmp(S->rows[0].title, "1. SomeBody") && !strncmp(S->rows[0].subtitle, "184K watching, Pok", 18) && !strcmp(S->rows[1].subtitle, "42.1K watching, Just Talking") && !strcmp(S->rows[2].subtitle, "950 watching"));
    desktop_event(PHONE_EV_ROW(9)); CHECK(t_page < 0); ft_body[0] = 0; go(PHONE_EV_ROW(1)); CHECK(on_chat); UNTIL(st == TWS_ON && !strcmp((char *)FT.channel, "salt_marsh"));
    press(PHONE_PAD_CIRCLE); run(200); CHECK(page == P_TRENDING && S->row_count == 3 && S->row_focus == 1 && !strstr(ft_body, "{streams(")); desktop_event(PHONE_EV_PAGE(P_CHANNELS)); run(200); CHECK(text(1, "salt_marsh"));
    go(EV_CHAT_SHOW); press(PHONE_PAD_CIRCLE); CHECK(page == P_CHANNELS); desktop_event(PHONE_EV_PAGE(P_ALERTS)); run(200); CHECK(S->row_count == 0); desktop_event(PHONE_EV_PAGE(P_CHANNELS)); run(100);
    go(EV_CHAT_OFF); UNTIL(st == TWS_OFF && !FT.channel[0]); run(100); CHECK(S->ints[1] == 0 && text(0, "Open a channel to read its chat.") && S->ints[0] == 3);
    CHECK(!FT.bad); desktop_stop(); ft_stop();
    return done();
}
