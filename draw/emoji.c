// emoji.c - see emoji.h
#include <string.h>
#include "emoji.h"
#include "emoji_data.h"   // build/: EMOJI_KEY (sorted), EMOJI_DATA (a 16-color RGBA palette, then 4 bits a pixel)

#define RI0 0x1F1E6u      // the regional indicators: two of them are a flag
#define RI1 0x1F1FFu
_Static_assert(EMOJI_PX == EMOJI_SIDE, "tools/emoji.py's size");

static int find(uint32_t key) {
    int lo = 0, hi = EMOJI_COUNT - 1;
    while (lo <= hi) { int m = (lo + hi) / 2; if (EMOJI_KEY[m] == key) return m; if (EMOJI_KEY[m] < key) lo = m + 1; else hi = m - 1; }
    return -1;
}
static int shapes(uint32_t c) { return c == 0xFE0F || c == 0xFE0E || c == 0x20E3 || (c >= 0x1F3FB && c <= 0x1F3FF) || (c >= 0xE0020 && c <= 0xE007F); }

int emoji_at(const uint32_t *cp, int n, int i, int *used) {
    uint32_t c = cp[i]; int id = -1, k = i + 1; *used = 0;
    if (c >= RI0 && c <= RI1) {
        if (k < n && cp[k] >= RI0 && cp[k] <= RI1) id = find(0x80000000u | ((c - RI0) * 26 + (cp[k++] - RI0)));
    } else if (c >= 0x2000) id = find(c);
    if (id < 0) { if (c >= 0x1F000 && c < 0x20000) *used = k - i; return -1; }
    for (;;) {                                         // what only shapes it, and what is joined to it (a family: its first)
        while (k < n && shapes(cp[k])) k++;
        if (k + 1 < n && cp[k] == 0x200D && cp[k + 1] >= 0x2000) k += 2; else break;
    }
    *used = k - i; return id;
}
void emoji_rgba(int id, uint8_t out[EMOJI_SIDE * EMOJI_SIDE * 4]) {
    const uint8_t *e = EMOJI_DATA[id >= 0 && id < EMOJI_COUNT ? id : 0], *px = e + 64;
    for (int j = 0; j < EMOJI_PX * EMOJI_PX; j++) memcpy(out + 4 * j, e + 4 * ((px[j / 2] >> (j & 1 ? 4 : 0)) & 15), 4);
}
