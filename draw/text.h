// text.h - drawing into the page's picture: letters (DejaVu Sans, build/font_data.h), boxes and small pictures.
// The picture is B, G, R, x bytes (bc7.h wants it so). Colors are 0xRRGGBB. Everything is clipped to c's box.
#pragma once
#include <stddef.h>
#include <stdint.h>

typedef struct { uint8_t *px; int w, h; int x0, y0, x1, y1; } canvas;   // x0..y1: where drawing is let through
enum { FACE_BOLD = 1 };                     // a face: size (0, 1, 2) * 2, plus FACE_BOLD
typedef struct { uint32_t cp; int16_t adv, left, up, w, h; uint32_t at; } font_glyph;
typedef struct { const font_glyph *g; const uint8_t *px; int n, up, down; } font_face;

const font_face *text_face(int face);
int  text_has(int face, uint32_t cp);
int  text_adv(int face, uint32_t cp);                                   // (a letter the font lacks: a small box's)
void text_glyph(canvas *c, int face, int x, int base, uint32_t cp, int color);
int  text_width(int face, const char *s);
int  text_draw(canvas *c, int face, int x, int base, const char *s, int color, int max_w);   // ends in "..." past max_w; returns its width
uint32_t text_next(const char **s);                                     // the next character; a broken one is U+FFFD
void box(canvas *c, int x, int y, int w, int h, int color);
void box_round(canvas *c, int x, int y, int w, int h, int color);       // its corners taken off
void picture(canvas *c, int x, int y, int w, int h, const uint8_t *rgba, int sw, int sh);   // scaled to w x h
