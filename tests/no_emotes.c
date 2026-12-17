// no_emotes.c - stands in for twitch/emotes.c in the drawing tests: made-up emotes, there at once
#include <stdio.h>
#include "fake_emote.h"
#include "tw.h"
void em_lock(void) {}
void em_unlock(void) {}
unsigned em_generation(void) { return 0; }
int em_get(const char *id, em_pic *out) {
    static struct { char id[72]; uint8_t px[84 * 28 * 4]; int w, h; } E[16]; static int n;
    for (int i = 0; i < 16; i++) if (E[i].w && !strcmp(E[i].id, id)) { *out = (em_pic){E[i].w, E[i].h, E[i].px}; return 1; }
    int i = n++ % 16; E[i].w = 0;
    if (!fake_emote(id, E[i].px, &E[i].w, &E[i].h)) return 0;
    snprintf(E[i].id, sizeof E[i].id, "%s", id); *out = (em_pic){E[i].w, E[i].h, E[i].px}; return 1;
}
