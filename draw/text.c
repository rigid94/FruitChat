// text.c - see text.h
#include <string.h>
#include "text.h"
#include "font_data.h"    // build/: FACES

const font_face *text_face(int face) { return &FACES[face < 0 ? 0 : face > 5 ? 5 : face]; }
static const font_glyph *find(const font_face *f, uint32_t cp) {
    int lo = 0, hi = f->n - 1;
    while (lo <= hi) { int m = (lo + hi) / 2; if (f->g[m].cp == cp) return &f->g[m]; if (f->g[m].cp < cp) lo = m + 1; else hi = m - 1; }
    return NULL;
}
static const font_glyph *any(const font_face **f, int face, uint32_t cp) {   // (the bold one has fewer signs: the regular's then)
    *f = text_face(face); const font_glyph *g = find(*f, cp);
    if (!g && (face & FACE_BOLD)) { *f = text_face(face & ~FACE_BOLD); g = find(*f, cp); }
    return g;
}
int text_has(int face, uint32_t cp) { const font_face *f; return any(&f, face, cp) != NULL; }
int text_adv(int face, uint32_t cp) { const font_face *f; const font_glyph *g = any(&f, face, cp); return g ? g->adv : text_face(face)->up * 3 / 4; }

static void mix(uint8_t *p, int color, int a) {   // a: 0..255
    int s[3] = {color & 255, color >> 8 & 255, color >> 16 & 255};
    for (int i = 0; i < 3; i++) p[i] = (uint8_t)(p[i] + ((s[i] - p[i]) * a + (s[i] > p[i] ? 127 : -127)) / 255);
}
void text_glyph(canvas *c, int face, int x, int base, uint32_t cp, int color) {
    const font_face *f; const font_glyph *g = any(&f, face, cp);
    if (!g) {                                                                // a letter it lacks: an empty box
        int w = text_adv(face, cp) - 2, h = text_face(face)->up * 3 / 4;
        box(c, x + 1, base - h, w, 1, color); box(c, x + 1, base - 1, w, 1, color); box(c, x + 1, base - h, 1, h, color); box(c, x + w, base - h, 1, h, color);
        return;
    }
    const uint8_t *s = f->px + g->at; int gx = x + g->left, gy = base - g->up;
    for (int y = 0; y < g->h; y++) {
        if (gy + y < c->y0 || gy + y >= c->y1) continue;
        for (int i = 0; i < g->w; i++) { int a = s[y * g->w + i]; if (a && gx + i >= c->x0 && gx + i < c->x1) mix(c->px + ((size_t)(gy + y) * (size_t)c->w + (size_t)(gx + i)) * 4, color, a); }
    }
}

uint32_t text_next(const char **s) {
    const uint8_t *p = (const uint8_t *)*s; uint32_t c = p[0]; int n = c < 0x80 ? 0 : c >= 0xF0 && c < 0xF5 ? 3 : c >= 0xE0 && c < 0xF0 ? 2 : c >= 0xC2 && c < 0xE0 ? 1 : -1;
    if (n < 0) { (*s)++; return 0xFFFD; }
    if (n) c &= 0x3Fu >> n;
    for (int i = 1; i <= n; i++) { if ((p[i] & 0xC0) != 0x80) { *s += i; return 0xFFFD; } c = c << 6 | (p[i] & 0x3Fu); }
    *s += n + 1; return c;
}
int text_width(int face, const char *s) { int w = 0; while (*s) w += text_adv(face, text_next(&s)); return w; }
int text_draw(canvas *c, int face, int x, int base, const char *s, int color, int max_w) {
    int w = 0, cut = max_w > 0 && text_width(face, s) > max_w, dots = 3 * text_adv(face, '.');
    while (*s) {
        uint32_t cp = text_next(&s); int a = text_adv(face, cp);
        if (cut && w + a > max_w - dots) { for (int i = 0; i < 3; i++) { text_glyph(c, face, x + w, base, '.', color); w += dots / 3; } break; }
        text_glyph(c, face, x + w, base, cp, color); w += a;
    }
    return w;
}

void box(canvas *c, int x, int y, int w, int h, int color) {
    int x1 = x + w, y1 = y + h; if (x < c->x0) x = c->x0; if (y < c->y0) y = c->y0; if (x1 > c->x1) x1 = c->x1; if (y1 > c->y1) y1 = c->y1;
    for (; y < y1; y++) for (int i = x; i < x1; i++) { uint8_t *p = c->px + ((size_t)y * (size_t)c->w + (size_t)i) * 4; p[0] = (uint8_t)color; p[1] = (uint8_t)(color >> 8); p[2] = (uint8_t)(color >> 16); p[3] = 255; }
}
void box_round(canvas *c, int x, int y, int w, int h, int color) { box(c, x + 1, y, w - 2, 1, color); box(c, x, y + 1, w, h - 2, color); box(c, x + 1, y + h - 1, w - 2, 1, color); }

void picture(canvas *c, int x, int y, int w, int h, const uint8_t *rgba, int sw, int sh) {
    for (int j = 0; j < h; j++) {
        if (y + j < c->y0 || y + j >= c->y1) continue;
        float v0 = (float)j * sh / h, v1 = (float)(j + 1) * sh / h;
        for (int i = 0; i < w; i++) {
            if (x + i < c->x0 || x + i >= c->x1) continue;
            float u0 = (float)i * sw / w, u1 = (float)(i + 1) * sw / w, sum[4] = {0, 0, 0, 0}, all = 0;
            for (int sy = (int)v0; sy < sh && sy < v1; sy++) {               // every pixel under this one, by how much of it is
                float wy = (sy + 1 < v1 ? sy + 1 : v1) - (sy > v0 ? sy : v0);
                for (int sx = (int)u0; sx < sw && sx < u1; sx++) {
                    float k = wy * ((sx + 1 < u1 ? sx + 1 : u1) - (sx > u0 ? sx : u0)); const uint8_t *s = rgba + ((size_t)sy * (size_t)sw + (size_t)sx) * 4;
                    float a = k * s[3]; sum[0] += s[0] * a; sum[1] += s[1] * a; sum[2] += s[2] * a; sum[3] += a; all += k;
                }
            }
            if (all <= 0 || sum[3] < 1) continue;
            int r = (int)(sum[0] / sum[3] + .5f), g = (int)(sum[1] / sum[3] + .5f), b = (int)(sum[2] / sum[3] + .5f), a = (int)(sum[3] / all + .5f);
            mix(c->px + ((size_t)(y + j) * (size_t)c->w + (size_t)(x + i)) * 4, r << 16 | g << 8 | b, a > 255 ? 255 : a);
        }
    }
}
