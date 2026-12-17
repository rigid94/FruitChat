// test_irc.c - the lines of chat taken apart
#include <string.h>
#include <stdlib.h>
#include "check.h"
#include "tw.h"
static tw_event e;
#define P(s) tw_parse(s, &e)
#define WHO ":ann!ann@ann.tmi.twitch.tv "
int main(void) {
    P("@badge-info=subscriber/14;badges=moderator/1,subscriber/12,partner/1;color=#1E90FF;display-name=Ann;emotes=25:0-4,12-16/1902:6-10;id=ab-1;user-id=77 " WHO "PRIVMSG #chan :Kappa Keepo Kappa: hi");
    CHECK(e.ev == TW_LINE && !strcmp(e.channel, "chan") && !strcmp(e.name, "Ann") && !strcmp(e.id, "ab-1") && !strcmp(e.user_id, "77"));
    CHECK(e.color == 0x1E90FF && e.badges == (BADGE_MOD | BADGE_SUB | BADGE_VERIFIED) && !strcmp(e.text, "Kappa Keepo Kappa: hi") && !e.action && !e.bits);
    CHECK(e.nemotes == 3 && e.emotes[0].from == 0 && e.emotes[1].from == 6 && !strcmp(e.emotes[1].id, "1902") && e.emotes[2].to == 16);
    P("@badges=;color=;display-name=;emotes=;bits=250 " WHO "PRIVMSG #chan :Cheer250 nice");
    CHECK(e.ev == TW_LINE && !strcmp(e.name, "ann") && e.color == -1 && e.bits == 250 && e.badges == 0 && e.nemotes == 0);
    P("@color=#zzzzzz " WHO "PRIVMSG #chan :\001ACTION waves\001"); CHECK(e.action && !strcmp(e.text, "waves") && e.color == -1);
    P(WHO "PRIVMSG #chan :no tags"); CHECK(e.ev == TW_LINE && !strcmp(e.name, "ann"));
    P(WHO "PRIVMSG #chan :"); CHECK(e.ev == TW_LINE && !e.text[0]);
    // bad emotes: backwards, ids with a slash or dots, over one another, numbers too long
    P("@emotes=25:4-0/..:0-1/a%2f:0-1/30:0-3/31:2-5/32:99999999-3/33:7-8 " WHO "PRIVMSG #chan :abcdefghij");
    CHECK(e.nemotes == 2 && !strcmp(e.emotes[0].id, "30") && !strcmp(e.emotes[1].id, "33"));
    { char b[6000] = "@emotes=25:"; for (int i = 0; i < 200; i++) sprintf(b + strlen(b), "%s%d-%d", i ? "," : "", i * 3, i * 3 + 1); strcat(b, " " WHO "PRIVMSG #chan :x"); P(b); CHECK(e.nemotes == TW_EMOTES); }
    // the alerts
    P("@msg-id=resub;display-name=Bo;system-msg=Bo\\shas\\ssubscribed\\sfor\\s5\\smonths\\:\\sthanks!;user-id=8 :tmi.twitch.tv USERNOTICE #chan :love it");
    CHECK(e.ev == TW_ALERT && e.alert == AL_SUB && !strcmp(e.system, "Bo has subscribed for 5 months; thanks!") && !strcmp(e.text, "love it"));
    P("@msg-id=sub;login=bo;system-msg=Bo\\ssubscribed. :tmi.twitch.tv USERNOTICE #chan"); CHECK(e.alert == AL_SUB && !strcmp(e.name, "bo") && !e.text[0]);
    P("@msg-id=submysterygift;msg-param-mass-gift-count=20;msg-param-community-gift-id=991;system-msg=Bo\\sis\\sgifting\\s20 :tmi.twitch.tv USERNOTICE #chan"); CHECK(e.alert == AL_GIFTS && e.count == 20 && !strcmp(e.batch, "991"));
    P("@msg-id=subgift;msg-param-community-gift-id=991;system-msg=x :tmi.twitch.tv USERNOTICE #chan"); CHECK(e.alert == AL_GIFT && !strcmp(e.batch, "991"));
    P("@msg-id=raid;msg-param-viewerCount=15;system-msg=15\\sraiders :tmi.twitch.tv USERNOTICE #chan"); CHECK(e.alert == AL_RAID && e.count == 15);
    P("@msg-id=announcement;system-msg= :tmi.twitch.tv USERNOTICE #chan :hello all"); CHECK(e.ev == TW_NOTE && !strcmp(e.system, "Announcement") && !strcmp(e.text, "hello all"));
    P("@msg-id=something-new;system-msg= :tmi.twitch.tv USERNOTICE #chan"); CHECK(e.ev == TW_NONE);
    // moderation
    P("@login=x;target-msg-id=ab-1 :tmi.twitch.tv CLEARMSG #chan :gone"); CHECK(e.ev == TW_DELETE && !strcmp(e.id, "ab-1"));
    P("@ban-duration=60;target-user-id=77 :tmi.twitch.tv CLEARCHAT #chan :ann"); CHECK(e.ev == TW_CLEAR && !strcmp(e.user_id, "77"));
    P("@room-id=1 :tmi.twitch.tv CLEARCHAT #chan"); CHECK(e.ev == TW_CLEAR && !e.user_id[0]);
    P(":tmi.twitch.tv CLEARCHAT #chan :ann"); CHECK(e.ev == TW_NONE);
    // the rest
    P("PING :tmi.twitch.tv"); CHECK(e.ev == TW_PING && !strcmp(e.text, "tmi.twitch.tv"));
    P(":tmi.twitch.tv 001 justinfan1 :Welcome"); CHECK(e.ev == TW_WELCOME);
    P(":tmi.twitch.tv RECONNECT"); CHECK(e.ev == TW_RECONNECT);
    P(":tmi.twitch.tv NOTICE * :Login unsuccessful"); CHECK(e.ev == TW_REFUSED);
    P("@msg-id=slow_on :tmi.twitch.tv NOTICE #chan :Slow mode is on"); CHECK(e.ev == TW_NOTE);
    P("@a=b :tmi.twitch.tv ROOMSTATE #chan"); CHECK(e.ev == TW_JOINED);
    const char *junk[] = {"", "@", "@a", "@a ", ":", ":x", ":x ", "PRIVMSG", "PRIVMSG #", "PRIVMSG #chan", "@id=\\ :a PRIVMSG #chan :x", ":a PRIVMSG #aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa :x", "@emotes=: PRIVMSG #c :x", "@emotes=1 PRIVMSG #c :x", "@emotes=1:2 PRIVMSG #c :x", "@emotes=1:2- PRIVMSG #c :x", "@badges=/,,/ PRIVMSG #c :x"};
    for (size_t i = 0; i < sizeof junk / sizeof *junk; i++) P(junk[i]);
    CHECK(e.ev == TW_LINE);
    { char *b = malloc(20000); srand(1); const char S[] = "@:;=#\\/,- 0123PRIVMSGUSERNOTICEemotes\x01\xC3\xF0"; for (int k = 0; k < 20000; k++) { int n = rand() % 300; for (int i = 0; i < n; i++) b[i] = S[rand() % (int)(sizeof S - 1)]; b[n] = 0; P(b); } 
      strcpy(b, WHO "PRIVMSG #chan :"); size_t l = strlen(b); for (int i = 0; i < 9000; i++) b[l + (size_t)i] = i % 2 ? '\xA9' : '\xC3'; b[l + 9000] = 0; P(b); CHECK(strlen(e.text) < TW_TEXT && (strlen(e.text) & 1) == 0); free(b); }
    // channel names
    char c[TW_CHANNEL];
    CHECK(!tw_channel_name(" #Some_Chan9 ", c) && !strcmp(c, "some_chan9"));
    CHECK(!tw_channel_name("https://www.twitch.tv/SomeOne?x=1", c) && !strcmp(c, "someone"));
    CHECK(!tw_channel_name("twitch.tv/someone/videos", c) && !strcmp(c, "someone"));
    CHECK(tw_channel_name("", c) && tw_channel_name("two words", c) && tw_channel_name("a\r\nJOIN #b", c) && tw_channel_name("abcdefghijklmnopqrstuvwxyz", c) && tw_channel_name("caf\xC3\xA9", c));
    CHECK(tw_mentions("hey @Ann!", "ann") && tw_mentions("ANN", "ann") && !tw_mentions("banner ann_2 annie", "ann") && !tw_mentions("hey", "") && tw_mentions("annie ann", "ann"));
    return done();
}
