// fake_emote.h - made-up emotes for the tests: shapes in a color that comes from the id. "none": it has no picture.
#pragma once
#include <stdint.h>
#include <string.h>
static inline int fake_emote(const char *id, uint8_t *px, int *w, int *h) {   // px: 84 * 28 * 4 at least
    unsigned k = 5381; for (const char *s = id; *s; s++) k = k * 33 + (unsigned char)*s;
    if (!strcmp(id, "none")) return 0;
    *h = 28; *w = !strcmp(id, "wide") ? 84 : 28;
    for (int y = 0; y < *h; y++) for (int x = 0; x < *w; x++) {
        int dx = x * 2 - *w + 1, dy = y * 2 - *h + 1, r = dx * dx * 28 * 28 / (*w * *w) + dy * dy, in = k & 1 ? r < 27 * 27 : (dx < 0 ? -dx : dx) * 28 / *w < 14 + y / 2;
        int eye = y > 8 && y < 13 && ((x > *w / 3 - 3 && x < *w / 3 + 1) || (x > *w * 2 / 3 - 1 && x < *w * 2 / 3 + 3)), mouth = y > 17 && y < 21 && x > *w / 3 && x < *w * 2 / 3;
        uint8_t *p = px + (y * *w + x) * 4;
        p[0] = eye || mouth ? 20 : (uint8_t)(120 + k % 130); p[1] = eye || mouth ? 20 : (uint8_t)(90 + k / 131 % 150); p[2] = eye || mouth ? 20 : (uint8_t)(60 + k / 977 % 190); p[3] = in ? 255 : 0;
    }
    return 1;
}
