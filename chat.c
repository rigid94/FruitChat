// chat.c - see chat.h
#include <stdio.h>
#include <string.h>
#include "chat.h"

void chat_clear(chat *c) {
    unsigned rev = c->rev; memset(c, 0, sizeof *c); c->rev = rev + 1;
}
const chat_ring *chat_view(const chat *c) { return c->paused ? &c->held : &c->now; }
const chat_msg *chat_at(const chat_ring *r, int i) { return i < 0 || i >= r->n ? NULL : &r->m[(r->head - 1 - i + 2 * CHAT_KEEP) % CHAT_KEEP]; }

static void count(chat *c, long now) {
    if (now != c->sec_at) {
        long gap = now - c->sec_at; if (gap < 0 || gap > 6) gap = 6;
        for (; gap > 0; gap--) { memmove(c->sec + 1, c->sec, 5 * sizeof *c->sec); c->sec[0] = 0; }
        c->sec_at = now;
    }
    c->sec[0]++;
}
int chat_rate(const chat *c, long now) {
    int s = 0; long gap = now - c->sec_at;                     // (the second that's running isn't counted)
    for (int i = 0; i < 6; i++) if (gap >= 0 && i + gap >= 1 && i + gap <= 5) s += c->sec[i];
    return (s + 2) / 5;
}

static int seen_batch(chat *c, const char *mark, int add) {
    if (!mark[0]) return 0;
    for (int i = 0; i < 8; i++) if (!strcmp(c->batch[i], mark)) return 1;
    if (add) snprintf(c->batch[c->nbatch++ % 8], sizeof c->batch[0], "%s", mark);
    return 0;
}
static void alert(chat *c, int kind, const char *text, long now) {
    int n = c->nalerts < CHAT_ALERTS ? c->nalerts++ : CHAT_ALERTS - 1;
    memmove(c->alerts + 1, c->alerts, (size_t)n * sizeof *c->alerts);
    chat_alert *a = &c->alerts[0]; a->kind = kind; a->at = now;
    size_t l = strlen(text); if (l >= sizeof a->text) { l = sizeof a->text - 1; while (l && ((unsigned char)text[l] & 0xC0) == 0x80) l--; }
    memcpy(a->text, text, l); a->text[l] = 0;
}

int chat_add(chat *c, const tw_event *e, const char *me, long now, char *line, size_t line_n) {
    int kind = CH_NOTHING; if (line_n) line[0] = 0;
    if (e->ev == TW_ALERT && e->alert == AL_GIFT && seen_batch(c, e->batch, 0)) return CH_NOTHING;   // (one of a batch told already)
    if (e->ev == TW_ALERT && e->alert == AL_GIFTS && seen_batch(c, e->batch, 1)) return CH_NOTHING;
    chat_msg *m = &c->now.m[c->now.head];
    m->e = *e; m->gone = 0; m->mention = e->ev == TW_LINE && tw_mentions(e->text, me);
    c->now.head = (c->now.head + 1) % CHAT_KEEP; if (c->now.n < CHAT_KEEP) c->now.n++;
    if (e->ev == TW_LINE) count(c, now);
    if (c->paused) c->fresh++;
    c->rev++;
    if (e->ev == TW_ALERT) {
        kind = e->alert == AL_RAID ? CH_RAID : CH_SUB;
        if (e->system[0]) snprintf(line, line_n, "%s", e->system);
        else snprintf(line, line_n, "%s %s", e->name, e->alert == AL_RAID ? "is raiding" : e->alert == AL_SUB ? "subscribed" : "gifted a sub");
        alert(c, kind, line, now);
    } else if (e->ev == TW_LINE && e->bits) {
        kind = CH_BITS; snprintf(line, line_n, "%s cheered %d bit%s", e->name, e->bits, e->bits == 1 ? "" : "s"); alert(c, kind, line, now);
    } else if (m->mention) {
        kind = CH_MENTION; snprintf(line, line_n, "%s mentioned you", e->name); alert(c, kind, line, now);
        snprintf(line, line_n, "%s: %s", e->name, e->text);
    }
    return kind;
}

// What a moderator removed: emptied at once, in both
static void drop(chat_msg *m) { memset(m, 0, sizeof *m); m->gone = 1; }
void chat_delete(chat *c, const char *id) {
    for (int k = 0; k < 2; k++) { chat_ring *r = k ? &c->held : &c->now; for (int i = 0; i < CHAT_KEEP; i++) if (r->m[i].e.id[0] && !strcmp(r->m[i].e.id, id)) { drop(&r->m[i]); c->rev++; } }
}
void chat_clear_user(chat *c, const char *user) {
    for (int k = 0; k < 2; k++) {
        chat_ring *r = k ? &c->held : &c->now;
        for (int i = 0; i < CHAT_KEEP; i++) if (r->m[i].e.ev && !r->m[i].gone && (!user[0] || !strcmp(r->m[i].e.user_id, user))) drop(&r->m[i]);
    }
    c->rev++;
}
void chat_pause(chat *c) { if (!c->paused) { c->held = c->now; c->paused = 1; c->fresh = 0; c->scroll = 0; c->rev++; } }
void chat_live(chat *c) { if (c->paused) { c->paused = c->fresh = c->scroll = 0; memset(&c->held, 0, sizeof c->held); c->rev++; } }
