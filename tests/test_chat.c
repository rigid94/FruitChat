// test_chat.c [folder] - the ring of messages and the drawing. With a folder: the pages drawn, for tools/shots.py
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "bc7.h"
#include "check.h"
#include "emoji.h"
#include "page.h"
#include "text.h"
static chat C; static tw_event e; static char toast[300]; static uint8_t px[PAGE_W * PAGE_H * 4 + 64]; static long now = 100;
static const char *dir;
static int in(const char *line) { tw_parse(line, &e); return chat_add(&C, &e, "nightowl", now, toast, sizeof toast); }
static int say(const char *who, const char *tags, const char *text) { char b[4000], id[12]; int i = 0; for (; text[i] > ' ' && text[i] != ';' && i < 10; i++) id[i] = text[i]; id[i] = 0;
    snprintf(b, sizeof b, "@%s;display-name=%s;user-id=%s;id=%s-%s :x!x@x PRIVMSG #c :%s", tags, who, who, who, id, text); return in(b); }
static void shot(const char *name, int size) {
    page_info p = {"pixel_harbor", "Live", "No messages yet", 1, size, chat_rate(&C, now)};
    memset(px, 0xAB, sizeof px); page_draw(&C, &p, px);
    CHECK(px[PAGE_W * PAGE_H * 4] == 0xAB);
    if (!dir) return;
    char f[300]; snprintf(f, sizeof f, "%s/%s.bgrx", dir, name); FILE *o = fopen(f, "wb"); if (o) { fwrite(px, 1, PAGE_W * PAGE_H * 4, o); fclose(o); }
}
static void mixed(void) {
    say("Lumen_Fox", "color=#FF69B4;badges=subscriber/6", "that landing was clean");
    say("bolt", "", "wait what just happened");
    say("Harbor_Mod", "color=#00FF7F;badges=moderator/1,subscriber/24", "Reminder: no spoilers for the last mission please, some people are still on chapter two");
    say("quietstorm", "color=#0000FF;emotes=25:0-4,6-10/wide:20-27", "Kappa Kappa and then WideLaff");
    in("@msg-id=resub;display-name=TidePool;user-id=9;id=r1;color=#8A2BE2;badges=subscriber/12;system-msg=TidePool\\ssubscribed\\sat\\sTier\\s1.\\sThey've\\ssubscribed\\sfor\\s14\\smonths! :tmi.twitch.tv USERNOTICE #c :over a year in this chat \xF0\x9F\x8E\x89");
    say("marisol", "color=#FFD700;badges=vip/1", "\xC2\xBFy el coche? \xF0\x9F\x98\x82\xF0\x9F\x98\x82 no lo puedo creer \xE2\x9D\xA4\xEF\xB8\x8F");
    say("Kestrel", "color=#FF4500;bits=500", "Cheer500 take my money");
    say("\xD0\x90\xD0\xBD\xD1\x8F", "color=#2E8B57", "\xD0\xBF\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82 \xD0\xB2\xD1\x81\xD0\xB5\xD0\xBC \xF0\x9F\x91\x8B\xF0\x9F\x8F\xBD");
    say("ferro", "color=#1E90FF", "@NightOwl did you see that?");
    in("@msg-id=raid;display-name=Saltmarsh;msg-param-viewerCount=212;system-msg=212\\sraiders\\sfrom\\sSaltmarsh\\shave\\sjoined! :tmi.twitch.tv USERNOTICE #c");
    say("pixel_harbor", "color=#FF0000;badges=broadcaster/1", "hello raiders, welcome in!");
    say("zed", "color=#9ACD32", "\001ACTION waves at everyone\001");
}
int main(int c, char **v) {
    dir = c > 1 ? v[1] : NULL;
    shot("chat_empty", 1);
    // ---- the ring
    CHECK(say("ann", "", "hi") == CH_NOTHING && C.now.n == 1 && !strcmp(chat_at(chat_view(&C), 0)->e.text, "hi") && !chat_at(chat_view(&C), 1));
    CHECK(say("ann", "", "yo NightOwl") == CH_MENTION && !strcmp(toast, "ann: yo NightOwl") && C.nalerts == 1);
    CHECK(say("ann", "bits=1", "Cheer1") == CH_BITS && !strcmp(toast, "ann cheered 1 bit"));
    CHECK(in("@msg-id=raid;system-msg=9\\sraiders :t USERNOTICE #c") == CH_RAID && !strcmp(C.alerts[0].text, "9 raiders") && C.nalerts == 3);
    // a gift batch is told once, the gifts in it not again; a gift by itself is
#define BATCH "@msg-id=submysterygift;msg-param-community-gift-id=77;system-msg=five :t USERNOTICE #c"
#define GIFT(b) "@msg-id=subgift;msg-param-community-gift-id=" b ";system-msg=one :t USERNOTICE #c"
    int n0 = C.now.n; CHECK(in(BATCH) == CH_SUB); for (int i = 0; i < 5; i++) CHECK(in(GIFT("77")) == CH_NOTHING); CHECK(in(GIFT("78")) == CH_SUB && in(GIFT("")) == CH_SUB && in(GIFT("")) == CH_SUB); CHECK(C.now.n == n0 + 4);
    for (int i = 0; i < 400; i++) { char t[20]; snprintf(t, sizeof t, "m%d", i); say(i & 1 ? "odd" : "even", "", t); }
    CHECK(C.now.n == CHAT_KEEP && !strcmp(chat_at(chat_view(&C), 0)->e.text, "m399") && !strcmp(chat_at(chat_view(&C), CHAT_KEEP - 1)->e.text, "m100"));
    for (int i = 0; i < 30; i++) in("@msg-id=raid;system-msg=r :t USERNOTICE #c");
    CHECK(C.nalerts == CHAT_ALERTS);
    // paused: what is looked at stays, new ones are counted, what moderators remove goes from both
    chat_pause(&C); C.scroll = 50; for (int i = 0; i < 350; i++) say("late", "", "z"); CHECK(C.fresh == 350 && !strcmp(chat_at(chat_view(&C), 30)->e.text, "m399"));
    unsigned r0 = C.rev; chat_delete(&C, "odd-m399"); CHECK(C.rev != r0 && chat_at(chat_view(&C), 30)->gone && !chat_at(chat_view(&C), 30)->e.text[0]);
    chat_clear_user(&C, "even"); CHECK(chat_at(chat_view(&C), 31)->gone); chat_clear_user(&C, "late");
    shot("paused_holes", 1); chat_live(&C); CHECK(!C.paused && !C.scroll); for (int i = 0; i < CHAT_KEEP; i++) CHECK(chat_at(chat_view(&C), i)->gone);
    say("x", "", "y"); chat_clear_user(&C, ""); CHECK(chat_at(chat_view(&C), 0)->gone && !C.now.m[CHAT_KEEP / 2].e.text[0]);
    // the rate
    chat_clear(&C); CHECK(C.now.n == 0 && C.nalerts == 0); for (int s = 0; s < 10; s++, now++) for (int i = 0; i < 12; i++) say("q", "", "w"); CHECK(chat_rate(&C, now) == 12 && chat_rate(&C, now + 60) == 0);
    // ---- characters
    const char *s = "\xC3\xA9\xF0\x9F\x98\x82\xE2\x82x\xFF"; CHECK(text_next(&s) == 0xE9 && text_next(&s) == 0x1F602 && text_next(&s) == 0xFFFD && text_next(&s) == 'x' && text_next(&s) == 0xFFFD && !*s);
    CHECK(text_has(2, 0x416) && text_has(2, 0x3B1) && text_has(3, 0x2605) && !text_has(2, 0x4E2D));
    int used; uint32_t fam[] = {0x1F468, 0x200D, 0x1F469, 0x200D, 0x1F467, 'a'}, flag[] = {0x1F1FA, 0x1F1F8}, hand[] = {0x1F44B, 0x1F3FD}, heart[] = {0x2764, 0xFE0F};
    CHECK(emoji_at(fam, 6, 0, &used) >= 0 && used == 5); CHECK(emoji_at(flag, 2, 0, &used) >= 0 && used == 2); CHECK(emoji_at(hand, 2, 0, &used) >= 0 && used == 2); CHECK(emoji_at(heart, 2, 0, &used) >= 0 && used == 2);
    CHECK(emoji_at(flag, 1, 0, &used) < 0 && used == 1); CHECK(emoji_at(fam, 6, 5, &used) < 0 && !used);
    // ---- the pages
    chat_clear(&C); mixed(); shot("chat_small", 0); shot("chat_medium", 1); shot("chat_large", 2);
    { struct timespec a, b; page_info p = {"pixel_harbor", "Live", "", 1, 1, 0}; clock_gettime(CLOCK_MONOTONIC, &a); for (int i = 0; i < 20; i++) page_draw(&C, &p, px); clock_gettime(CLOCK_MONOTONIC, &b);
      printf("a page: %.1f ms (with the checks on)\n", ((double)(b.tv_sec - a.tv_sec) * 1e3 + (double)(b.tv_nsec - a.tv_nsec) / 1e6) / 20); }
    for (int i = 0; i < 4; i++) { mixed(); now++; }
    chat_pause(&C); C.scroll = 300; say("new", "", "line"); shot("chat_paused", 1); CHECK(C.scroll == 300); C.scroll = 1000000; shot("chat_top", 1); CHECK(C.scroll > 300 && C.scroll < 10000); chat_live(&C);
    // the worst: long words, no spaces, only emotes, strange letters, empty, every size
    chat_clear(&C); char w[1200] = ""; for (int i = 0; i < 480; i++) strcat(w, "W"); say("AVeryLongNameIndeedTwentyF", "", w);
    say("spam", "emotes=wide:0-3,5-8,10-13,15-18,20-23,25-28,30-33,35-38,40-43,45-48", "wide wide wide wide wide wide wide wide wide wide");
    say("cjk", "", "\xE4\xB8\xAD\xE6\x96\x87 \xED\x95\x9C\xEA\xB8\x80 \xEF\xBC\xA1\xEF\xBC\xA2 a\xCC\x81\xCC\x81\xCC\x81\xCC\x81 z\xE2\x80\x8B\xE2\x80\x8Bz \xF0\x9F\xAB\xA8\xF0\x9F\x87\xBA"); say("nothing", "", ""); say("notloaded", "emotes=none:0-4", "Pog12 is a name"); say("braille", "", "\xE2\xA3\xBF\xE2\xA3\xBF\xE2\xA0\x80\xE2\xA3\xBF");
    for (int i = 0; i < 3; i++) { char t[30]; snprintf(t, sizeof t, "chat_worst%d", i); shot(t, i); }
    chat_clear(&C); w[0] = 0; for (int i = 0; i < 1000; i++) strcat(w, "\xE2\x80\x8B"[0] && i % 2 ? " " : "i"); say("a", "", w); shot("long", 2); srand(3);
    for (int k = 0; k < 60; k++) { char b[700]; int n = rand() % 600; for (int i = 0; i < n; i++) b[i] = (char)(rand() % 255 + 1); for (int i = 0; i < n; i++) if (b[i] == '\n') b[i] = ' '; b[n] = 0; say("fuzz", "emotes=25:3-90,100-101", b); if (k % 10 == 9) { page_info p = {"x", "y", "z", 0, k % 3, 0}; page_draw(&C, &p, px); } }
    // ---- a texture: there and back
    { static uint8_t t[128 * 128], rgb[128 * 128 * 3]; mixed(); page_info p = {"pixel_harbor", "Live", "", 1, 1, 0}; page_draw(&C, &p, px); fs_bc7_pack(px + (256 * PAGE_W + 128) * 4, PAGE_W * 4, 128, t); fs_bc7_unpack(t, 128, rgb);
      long d = 0; for (int y = 0; y < 128; y++) for (int x = 0; x < 128; x++) for (int k = 0; k < 3; k++) d += labs((long)rgb[(y * 128 + x) * 3 + k] - px[((256 + y) * PAGE_W + 128 + x) * 4 + 2 - k]); printf("a texture is off by %.2f a channel\n", (double)d / (128 * 128 * 3)); CHECK(d < 128 * 128 * 3 * 6); }
    return done();
}
