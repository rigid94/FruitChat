// page.c - see page.h. A message is laid out as a row of pieces (letters, emoji, emotes, badges) broken into lines at
// the spaces; messages are then stacked from the bottom up, as many as fit.
#include <stdio.h>
#include <string.h>
#include "emoji.h"
#include "page.h"
#include "text.h"

#define TOP   46
#define FOOT  30
#define PAD   8
enum { C_BG = 0x10131A, C_BAR = 0x1A1F2A, C_LINE = 0x2B3242, C_TEXT = 0xE6E9F0, C_DIM = 0x98A1B3, C_ALERT = 0x22304A, C_ALERT_BAR = 0x5AA9FF,
       C_BITS = 0x3A2F14, C_BITS_BAR = 0xF2B63C, C_RAID = 0x3A2030, C_RAID_BAR = 0xFF7AA8, C_MENTION = 0x1B3328, C_MENTION_BAR = 0x52D08A,
       C_GOOD = 0x52D08A, C_WAIT = 0xF2B63C, C_BAD = 0xFF6B6B };

enum { P_GLYPH, P_EMOJI, P_EMOTE, P_BADGE, P_BREAK };
typedef struct { uint8_t kind, face; uint8_t space; int16_t x, w, line; int color; uint32_t what; } piece;
#define PIECES 2800
#define LINES  160
static piece P[PIECES]; static int np;                  // the message being laid out (one thread draws)
static int16_t line_h[LINES]; static int nlines;
static const tw_event *pe;                              // its event, for the emotes' ids

static void add(int kind, int face, uint32_t what, int w, int color, int space) {
    if (np < PIECES) P[np++] = (piece){.kind = (uint8_t)kind, .face = (uint8_t)face, .space = (uint8_t)space, .w = (int16_t)w, .color = color, .what = what};
}
static int unseen(uint32_t c) {                         // takes no room: joiners, directions, accents put on letters, odd tags
    return c < 0x20 || (c >= 0x7F && c < 0xA1 && c != 0xA0) || c == 0xAD || (c >= 0x300 && c <= 0x36F) || (c >= 0x483 && c <= 0x489) || (c >= 0x200B && c <= 0x200F) || (c >= 0x202A && c <= 0x202E) ||
           (c >= 0x2060 && c <= 0x206F) || (c >= 0x1AB0 && c <= 0x1AFF) || (c >= 0x1DC0 && c <= 0x1DFF) || (c >= 0x20D0 && c <= 0x20FF) || (c >= 0xFE00 && c <= 0xFE0F) || (c >= 0xFE20 && c <= 0xFE2F) || c == 0xFEFF || c == 0x34F || c >= 0xE0000;
}
static int emote_h(int size) { static const int H[] = {22, 26, 30}; return H[size]; }
// s as pieces. em: with the event's emotes in their places
static void words(const char *s, int size, int bold, int color, int em) {
    static uint32_t cp[TW_TEXT]; int n = 0, face = size * 2 + bold, k = 0;
    while (*s && n < TW_TEXT) cp[n++] = text_next(&s);
    for (int i = 0; i < n; ) {
        while (em && k < pe->nemotes && pe->emotes[k].to < i) k++;
        if (em && k < pe->nemotes && pe->emotes[k].from == i && pe->emotes[k].to < n) {
            em_pic pic; int h = emote_h(size);
            if (em_get(pe->emotes[k].id, &pic)) { int w = pic.w * h / pic.h; add(P_EMOTE, face, (uint32_t)k, (w < 4 ? 4 : w > 150 ? 150 : w) + 2, color, 0); i = pe->emotes[k].to + 1; continue; }
            for (int to = pe->emotes[k].to; i <= to; i++) add(P_GLYPH, face, cp[i], text_adv(face, cp[i]), C_DIM, 0);   // (its name until it's here)
            continue;
        }
        uint32_t c = cp[i]; int used, id = emoji_at(cp, n, i, &used);
        if (id >= 0) { add(P_EMOJI, face, (uint32_t)id, text_face(face)->up + 5, color, 0); i += used; continue; }
        if (used) { i += used; continue; }
        i++;
        if (c == 0xA0 || c == 0x3000 || (c >= 0x2000 && c <= 0x200A) || c == 0x202F) c = ' ';
        if (c >= 0xFF01 && c <= 0xFF5E) c -= 0xFEE0;    // (the wide forms of ASCII)
        if (c == ' ') { add(P_GLYPH, face, ' ', text_adv(face, ' '), color, 1); continue; }
        if (!unseen(c)) add(P_GLYPH, face, c, text_adv(face, c), color, 0);
    }
}
static int name_color(const tw_event *e) {
    static const int PICK[] = {0xFF7F7F, 0x7FB2FF, 0x6FD08C, 0xFFB347, 0xD59BFF, 0x5FD3D3, 0xFF8FC7, 0xC7D65A, 0x9FA8FF, 0xFF9E6B};
    int c = e->color;
    if (c < 0) { unsigned h = 5381; for (const char *s = e->name; *s; s++) h = h * 33 + (unsigned char)*s; return PICK[h % (sizeof PICK / sizeof *PICK)]; }
    int r = c >> 16, g = c >> 8 & 255, b = c & 255;
    while (r * 30 + g * 59 + b * 11 < 125 * 100) { r += (255 - r) / 6 + 1; g += (255 - g) / 6 + 1; b += (255 - b) / 6 + 1; }   // readable on the dark page
    return (r > 255 ? 255 : r) << 16 | (g > 255 ? 255 : g) << 8 | (b > 255 ? 255 : b);
}
static void said(const tw_event *e, int size) {          // badges, the name, what they wrote
    for (int b = 1; b <= BADGE_STAFF; b <<= 1) if (e->badges & b) add(P_BADGE, size * 2 + 1, (uint32_t)b, text_face(size * 2)->up + 5, 0, 0);
    int col = name_color(e);
    words(e->name, size, 1, col, 0); words(e->action ? " " : ": ", size, 0, e->action ? col : C_DIM, 0); words(e->text, size, 0, e->action ? col : C_TEXT, 1);
}
static int layout(const chat_msg *m, int size, int width) {   // -> its height
    const tw_event *e = pe = &m->e; np = 0;
    if (e->system[0]) words(e->system, size, e->ev == TW_ALERT, e->ev == TW_ALERT ? C_TEXT : C_DIM, 0);
    if (e->system[0] && e->text[0]) add(P_BREAK, 0, 0, 0, 0, 0);
    if (e->text[0] || e->ev == TW_LINE) said(e, size);
    int base = text_face(size * 2)->up + text_face(size * 2)->down + 1, x = 0, line = 0, word = 0, start = 0;
    line_h[0] = (int16_t)base;
    for (int i = 0; i < np; i++) {
        piece *p = &P[i];
        int full = p->kind != P_BREAK && !p->space && x + p->w > width && i > start;
        if (p->kind == P_BREAK || full) {
            if (line + 1 >= LINES) { np = i; break; }
            line++; line_h[line] = (int16_t)base; x = 0;
            if (p->kind == P_BREAK) { p->line = (int16_t)line; p->x = 0; word = start = i + 1; continue; }
            start = word > start ? word : i;             // the whole word goes down, or a long one breaks here
            for (int k = start; k < i; k++) { P[k].line = (int16_t)line; P[k].x = (int16_t)x; x += P[k].w; }
        }
        p->line = (int16_t)line; p->x = (int16_t)x; x += p->w;
        if (p->space || p->kind == P_EMOTE || p->kind == P_EMOJI) word = i + 1;
    }
    nlines = line + 1; int h = 0;
    for (int i = 0; i < np; i++) if (P[i].kind == P_EMOTE && line_h[P[i].line] < emote_h(size) + 2) line_h[P[i].line] = (int16_t)(emote_h(size) + 2);
    for (int i = 0; i < nlines; i++) h += line_h[i];
    return h;
}

static void badge(canvas *c, int x, int y, int side, int face, int which) {
    static const struct { int bit, color; uint32_t sign; } B[] = {{BADGE_OWNER, 0xD8433B, 0x25B6}, {BADGE_MOD, 0x2E9B4F, 'M'}, {BADGE_VIP, 0xC2419A, 'V'}, {BADGE_SUB, 0x5E6BD8, 0x2605}, {BADGE_VERIFIED, 0x2F86D6, 0x2713}, {BADGE_STAFF, 0x444C5E, 'S'}};
    for (size_t i = 0; i < sizeof B / sizeof *B; i++) if (B[i].bit == which) {
        box_round(c, x, y, side, side, B[i].color);
        text_glyph(c, face, x + (side - text_adv(face, B[i].sign)) / 2, y + side - (side - text_face(face)->up * 3 / 4) / 2, B[i].sign, 0xFFFFFF);
    }
}
static void paint(canvas *c, int x, int y, int size) {   // what layout() left, its top left corner at x, y
    static uint8_t rgba[EMOJI_SIDE * EMOJI_SIDE * 4]; int i = 0, up = text_face(size * 2)->up;
    for (int l = 0; l < nlines; y += line_h[l++]) {
        int base = y + (line_h[l] - up - text_face(size * 2)->down) / 2 + up;
        for (; i < np && P[i].line == l; i++) {
            const piece *p = &P[i]; int px = x + p->x;
            if (y + line_h[l] <= c->y0 || y >= c->y1) continue;
            if (p->kind == P_GLYPH) { if (p->what != ' ') text_glyph(c, p->face, px, base, p->what, p->color); }
            else if (p->kind == P_EMOJI) { emoji_rgba((int)p->what, rgba); picture(c, px + 1, base - up + 1, up + 3, up + 3, rgba, EMOJI_SIDE, EMOJI_SIDE); }
            else if (p->kind == P_BADGE) badge(c, px, base - up + 2, up + 1, p->face >= 3 ? p->face - 2 : 1, (int)p->what);
            else if (p->kind == P_EMOTE) { em_pic pic; if (em_get(pe->emotes[p->what].id, &pic)) picture(c, px + 1, y + (line_h[l] - emote_h(size)) / 2, p->w - 2, emote_h(size), pic.rgba, pic.w, pic.h); }
        }
    }
}

int page_step(int size) { return 3 * (text_face(size * 2)->up + text_face(size * 2)->down + 1); }

void page_draw(chat *c, const page_info *p, uint8_t *bgrx) {
    int size = p->size < 0 ? 0 : p->size >= PAGE_SIZES ? PAGE_SIZES - 1 : p->size, top = p->video ? PAGE_VIDEO_Y + PAGE_VIDEO_H : TOP, area = PAGE_H - top - FOOT, gap = 5;
    canvas cv = {bgrx, PAGE_W, PAGE_H, 0, 0, PAGE_W, PAGE_H};
    box(&cv, 0, 0, PAGE_W, PAGE_H, C_BG);
    const chat_ring *r = chat_view(c); const chat_msg *m;
    em_lock();
    if (c->scroll < 0) c->scroll = 0;
    if (c->scroll) {                                     // no further up than the oldest one at the top
        int all = gap; for (int i = 0; (m = chat_at(r, i)) && all < c->scroll + area; i++) if (!m->gone) all += layout(m, size, PAGE_W - 2 * PAD - 6) + gap + (m->e.ev == TW_LINE && !m->e.bits && !m->mention ? 0 : 8);
        if (c->scroll > all - area) c->scroll = all > area ? all - area : 0;
    }
    cv.y0 = top; cv.y1 = PAGE_H - FOOT;
    int y = PAGE_H - FOOT - gap + c->scroll, any = 0;
    for (int i = 0; y > top && (m = chat_at(r, i)); i++) {
        if (m->gone) continue;
        any = 1;
        int block = m->e.ev != TW_LINE || m->e.bits || m->mention, in = block ? 4 : 0, h = layout(m, size, PAGE_W - 2 * PAD - 6);
        y -= h + 2 * in;
        if (y < cv.y1) {
            if (block && m->e.ev != TW_NOTE) {
                int raid = m->e.alert == AL_RAID, bits = m->e.bits > 0, al = m->e.ev == TW_ALERT;
                box(&cv, 0, y, PAGE_W, h + 2 * in, raid ? C_RAID : al ? C_ALERT : bits ? C_BITS : C_MENTION);
                box(&cv, 0, y, 4, h + 2 * in, raid ? C_RAID_BAR : al ? C_ALERT_BAR : bits ? C_BITS_BAR : C_MENTION_BAR);
            }
            paint(&cv, PAD + (block ? 4 : 0), y + in, size);
        }
        y -= gap;
    }
    em_unlock();
    if (!any && p->empty) {
        int w = text_width(2, p->empty), x = w < PAGE_W - 2 * PAD ? (PAGE_W - w) / 2 : PAD;
        text_draw(&cv, 2, x, top + area / 2, p->empty, C_DIM, PAGE_W - 2 * PAD);
    }
    cv.y0 = 0; cv.y1 = PAGE_H;
    if (p->video) {
        box(&cv, 0, PAGE_VIDEO_Y, PAGE_W, PAGE_VIDEO_H, 0x000000);
        if (p->said && p->said[0]) { int tw = text_width(2, p->said); text_draw(&cv, 2, tw < PAGE_W - 24 ? (PAGE_W - tw) / 2 : 12, PAGE_VIDEO_Y + PAGE_VIDEO_H / 2 + 5, p->said, C_DIM, PAGE_W - 24); }
    }
    // the top: the channel, how the connection is
    box(&cv, 0, 0, PAGE_W, TOP, C_BAR); box(&cv, 0, TOP - 1, PAGE_W, 1, C_LINE);
    int w = text_width(0, p->state);
    text_draw(&cv, 0, PAGE_W - 12 - w, 28, p->state, C_DIM, 0);
    int dot = PAGE_W - 12 - w - 14; box_round(&cv, dot, 19, 8, 8, p->good > 0 ? C_GOOD : p->good < 0 ? C_BAD : C_WAIT); box_round(&cv, dot + 1, 20, 6, 6, p->good > 0 ? C_GOOD : p->good < 0 ? C_BAD : C_WAIT);
    text_draw(&cv, 5, 12, 30, p->channel, C_TEXT, dot - 24);
    // the bottom
    char s[80]; int fy = PAGE_H - FOOT;
    box(&cv, 0, fy, PAGE_W, FOOT, c->paused ? C_ALERT : C_BAR); box(&cv, 0, fy, PAGE_W, 1, C_LINE);
    if (c->paused) {
        if (c->fresh) snprintf(s, sizeof s, "Paused, %d new", c->fresh); else snprintf(s, sizeof s, "Paused");
        text_draw(&cv, 1, 12, fy + 20, s, C_TEXT, 0);
        snprintf(s, sizeof s, "Cross: back to live"); text_draw(&cv, 0, PAGE_W - 12 - text_width(0, s), fy + 20, s, C_DIM, 0);
    } else {
        text_draw(&cv, 0, 12, fy + 20, "Up: scroll back   Triangle: video", C_DIM, 0);
        if (p->note && p->note[0]) text_draw(&cv, 0, PAGE_W - 12 - text_width(0, p->note), fy + 20, p->note, C_TEXT, 0);
        else if (p->rate >= 1) { snprintf(s, sizeof s, "%d a second", p->rate); text_draw(&cv, 0, PAGE_W - 12 - text_width(0, s), fy + 20, s, C_DIM, 0); }
    }
}
