// emoji.h - emoji, from Noto Color Emoji (build/emoji_data.h, made by tools/emoji.py; both come from FruitDabs).
#pragma once
#include <stdint.h>
#define EMOJI_SIDE 32
// The emoji that begins at cp[i] (n characters in all): its number, and in *used how many characters it takes (with its
// skin tone, what is joined to it, a flag's second letter). -1: none there; *used is then 0, or 1 when the character
// is one no letter font has either (leave it out).
int emoji_at(const uint32_t *cp, int n, int i, int *used);
void emoji_rgba(int id, uint8_t out[EMOJI_SIDE * EMOJI_SIDE * 4]);
