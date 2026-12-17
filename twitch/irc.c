// irc.c - a line of Twitch chat taken apart: "@tags :who COMMAND #channel :text". See tw.h.
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "tw.h"

static void put(char *out, size_t cap, const char *s, size_t n) {   // n bytes of s; cut at a character when too long
    if (n >= cap) { n = cap - 1; while (n && ((unsigned char)s[n] & 0xC0) == 0x80) n--; }
    memcpy(out, s, n); out[n] = 0;
}
// A tag's value with its escapes (\s space, \: semicolon, \\, \r, \n) undone
static void unescape(char *out, size_t cap, const char *s, size_t n) {
    char b[1024]; size_t o = 0;
    for (size_t i = 0; i < n && o < sizeof b; i++) {
        char c = s[i];
        if (c == '\\') {
            if (++i >= n) break;
            c = s[i] == 's' ? ' ' : s[i] == ':' ? ';' : s[i] == 'r' || s[i] == 'n' ? ' ' : s[i];
        }
        b[o++] = c;
    }
    put(out, cap < sizeof b ? cap : sizeof b, b, o < sizeof b ? o : sizeof b - 1);
}
static int tag(const char *t, const char *end, const char *name, const char **v, size_t *n) {
    size_t l = strlen(name);
    while (t < end) {
        const char *e = memchr(t, ';', (size_t)(end - t)); if (!e) e = end;
        if ((size_t)(e - t) > l && t[l] == '=' && !memcmp(t, name, l)) { *v = t + l + 1; *n = (size_t)(e - *v); return 1; }
        t = e + 1;
    }
    *v = ""; *n = 0; return 0;
}
static void tag_text(const char *t, const char *end, const char *name, char *out, size_t cap) {
    const char *v; size_t n; tag(t, end, name, &v, &n); unescape(out, cap, v, n);
}
static int tag_int(const char *t, const char *end, const char *name) {
    const char *v; size_t n; tag(t, end, name, &v, &n);
    long r = 0; for (size_t i = 0; i < n && isdigit((unsigned char)v[i]) && r < 100000000; i++) r = r * 10 + (v[i] - '0');
    return (int)r;
}

static int badges_of(const char *v, size_t n) {   // "broadcaster/1,subscriber/12"
    static const struct { const char *name; int bit; } B[] = {{"broadcaster", BADGE_OWNER}, {"moderator", BADGE_MOD}, {"lead_moderator", BADGE_MOD}, {"vip", BADGE_VIP},
        {"subscriber", BADGE_SUB}, {"founder", BADGE_SUB}, {"partner", BADGE_VERIFIED}, {"staff", BADGE_STAFF}, {"admin", BADGE_STAFF}, {"global_mod", BADGE_STAFF}};
    int r = 0; const char *end = v + n;
    while (v < end) {
        const char *e = memchr(v, ',', (size_t)(end - v)); if (!e) e = end;
        const char *s = memchr(v, '/', (size_t)(e - v)); if (!s) s = e;
        for (size_t i = 0; i < sizeof B / sizeof *B; i++) if (strlen(B[i].name) == (size_t)(s - v) && !memcmp(B[i].name, v, (size_t)(s - v))) r |= B[i].bit;
        v = e + 1;
    }
    return r;
}
static int emote_id_ok(const char *s, size_t n) {   // it becomes part of an address: letters, digits, _ and - only
    if (!n || n >= sizeof ((tw_emote *)0)->id) return 0;
    for (size_t i = 0; i < n; i++) if (!isalnum((unsigned char)s[i]) && s[i] != '_' && s[i] != '-') return 0;
    return 1;
}
static int by_place(const void *a, const void *b) { return (int)((const tw_emote *)a)->from - (int)((const tw_emote *)b)->from; }
static int place(const char **p, const char *end, unsigned *v) {   // digits -> *v. 1: there were some (5 at most)
    int d = 0; *v = 0;
    while (*p < end && isdigit((unsigned char)**p) && d < 5) { *v = *v * 10 + (unsigned)(*(*p)++ - '0'); d++; }
    return d > 0;
}
static void emotes_of(tw_event *e, const char *v, size_t n) {   // "25:0-4,12-16/1902:6-10"
    const char *end = v + n;
    while (v < end) {
        const char *next = memchr(v, '/', (size_t)(end - v)); if (!next) next = end;
        const char *c = memchr(v, ':', (size_t)(next - v));
        if (c && emote_id_ok(v, (size_t)(c - v))) {
            const char *p = c + 1; unsigned a, b;
            while (p < next && e->nemotes < TW_EMOTES) {
                if (!place(&p, next, &a) || p >= next || *p++ != '-' || !place(&p, next, &b)) break;
                if (a <= b && b < TW_TEXT) { tw_emote *m = &e->emotes[e->nemotes++]; m->from = (uint16_t)a; m->to = (uint16_t)b; put(m->id, sizeof m->id, v, (size_t)(c - v)); }
                if (p >= next || *p++ != ',') break;
            }
        }
        v = next + 1;
    }
    qsort(e->emotes, (size_t)e->nemotes, sizeof *e->emotes, by_place);
    int k = 0;   // (two over the same characters: the first)
    for (int i = 0; i < e->nemotes; i++) if (!k || e->emotes[i].from > e->emotes[k - 1].to) { if (k != i) e->emotes[k] = e->emotes[i]; k++; }
    e->nemotes = k;
}

void tw_parse(const char *line, tw_event *e) {
    e->ev = TW_NONE; e->channel[0] = e->id[0] = e->user_id[0] = e->name[0] = e->system[0] = e->batch[0] = e->text[0] = 0;
    e->alert = e->count = e->bits = e->badges = e->action = e->nemotes = 0; e->color = -1;
    const char *t = "", *te = t, *p = line, *who = "";
    if (*p == '@') { t = p + 1; te = strchr(t, ' '); if (!te) return; p = te; while (*p == ' ') p++; }
    if (*p == ':') { who = p + 1; p = strchr(who, ' '); if (!p) return; while (*p == ' ') p++; }
    size_t cl = strcspn(p, " "); const char *cmd = p; p += cl; while (*p == ' ') p++;
#define IS(s) (cl == sizeof(s) - 1 && !memcmp(cmd, s, cl))
    if (IS("PING")) { e->ev = TW_PING; if (*p == ':') p++; put(e->text, sizeof e->text, p, strlen(p)); return; }
    if (IS("PONG")) { e->ev = TW_PONG; return; }
    if (IS("001")) { e->ev = TW_WELCOME; return; }
    if (IS("RECONNECT")) { e->ev = TW_RECONNECT; return; }
    int to_channel = *p == '#';
    if (to_channel) { p++; size_t l = strcspn(p, " "); if (l < sizeof e->channel) put(e->channel, sizeof e->channel, p, l); p += l; while (*p == ' ') p++; }
    const char *text = *p == ':' ? p + 1 : p;
    if (IS("NOTICE")) {
        if (!to_channel) e->ev = TW_REFUSED;                // (to nobody's channel: the sign-in was refused)
        else { e->ev = TW_NOTE; put(e->system, sizeof e->system, text, strlen(text)); }
        return;
    }
    if (!e->channel[0]) return;
    if (IS("ROOMSTATE")) { e->ev = TW_JOINED; return; }
    if (IS("CLEARMSG")) { tag_text(t, te, "target-msg-id", e->id, sizeof e->id); if (e->id[0]) e->ev = TW_DELETE; return; }
    if (IS("CLEARCHAT")) {
        tag_text(t, te, "target-user-id", e->user_id, sizeof e->user_id);
        if (e->user_id[0] || !*text) e->ev = TW_CLEAR;      // (somebody named and no id: not the whole chat)
        return;
    }
    int line_ = IS("PRIVMSG"), notice = IS("USERNOTICE");
#undef IS
    if (!line_ && !notice) return;
    const char *v; size_t n;
    tag_text(t, te, "id", e->id, sizeof e->id); tag_text(t, te, "user-id", e->user_id, sizeof e->user_id);
    tag_text(t, te, "display-name", e->name, sizeof e->name);
    if (!e->name[0]) { if (line_) put(e->name, sizeof e->name, who, strcspn(who, "! ")); else tag_text(t, te, "login", e->name, sizeof e->name); }
    tag(t, te, "badges", &v, &n); e->badges = badges_of(v, n);
    if (tag(t, te, "color", &v, &n) && n == 7 && *v == '#') { char h[7]; put(h, sizeof h, v + 1, 6); if (strspn(h, "0123456789abcdefABCDEF") == 6) e->color = (int)strtol(h, NULL, 16); }
    size_t tl = strlen(text);
    if (line_ && tl > 8 && !memcmp(text, "\001ACTION ", 8)) { e->action = 1; text += 8; tl -= 8; if (tl && text[tl - 1] == 1) tl--; }
    put(e->text, sizeof e->text, text, tl);
    tag(t, te, "emotes", &v, &n); emotes_of(e, v, n);
    if (line_) { e->ev = TW_LINE; e->bits = tag_int(t, te, "bits"); return; }

    char id[40]; tag_text(t, te, "msg-id", id, sizeof id); tag_text(t, te, "system-msg", e->system, sizeof e->system);
    e->ev = TW_NOTE;
    if (!strcmp(id, "sub") || !strcmp(id, "resub") || !strcmp(id, "giftpaidupgrade") || !strcmp(id, "anongiftpaidupgrade") || !strcmp(id, "primepaidupgrade")) e->alert = AL_SUB;
    else if (!strcmp(id, "subgift") || !strcmp(id, "anonsubgift")) e->alert = AL_GIFT;
    else if (!strcmp(id, "submysterygift") || !strcmp(id, "anonsubmysterygift")) { e->alert = AL_GIFTS; e->count = tag_int(t, te, "msg-param-mass-gift-count"); }
    else if (!strcmp(id, "raid")) { e->alert = AL_RAID; e->count = tag_int(t, te, "msg-param-viewerCount"); }
    else if (!strcmp(id, "announcement")) snprintf(e->system, sizeof e->system, "Announcement");
    if (e->alert) e->ev = TW_ALERT;
    if (e->alert == AL_GIFT || e->alert == AL_GIFTS) {
        tag_text(t, te, "msg-param-community-gift-id", e->batch, sizeof e->batch);
        if (!e->batch[0]) tag_text(t, te, "msg-param-origin-id", e->batch, sizeof e->batch);
    }
    if (!e->system[0] && !e->text[0]) e->ev = TW_NONE;
}

int tw_channel_name(const char *s, char out[TW_CHANNEL]) {
    while (isspace((unsigned char)*s)) s++;
    const char *h = strcasestr(s, "twitch.tv/"); if (h) s = h + 10;
    if (*s == '#' || *s == '@') s++;
    size_t n = 0;
    for (; isalnum((unsigned char)*s) || *s == '_'; s++) { if (n + 1 >= TW_CHANNEL) return -1; out[n++] = (char)tolower((unsigned char)*s); }
    out[n] = 0;
    if (h && (*s == '/' || *s == '?')) s += strlen(s);
    while (isspace((unsigned char)*s)) s++;
    return n && !*s ? 0 : -1;
}

static int word(int c) { return isalnum(c) || c == '_' || c >= 0x80; }
int tw_mentions(const char *text, const char *name) {
    size_t n = strlen(name); if (!n) return 0;
    for (const char *p = text; (p = strcasestr(p, name)); p++)
        if ((p == text || !word((unsigned char)p[-1])) && !word((unsigned char)p[n])) return 1;
    return 0;
}
