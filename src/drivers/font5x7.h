#pragma once
#include <stdint.h>

// Classic 5x7 font. Each glyph is 5 column bytes, bit 0 = top row.
// Covers ASCII 0x20 (space) through 0x5A ('Z'): digits, punctuation, uppercase.
#define FONT_FIRST 0x20
#define FONT_LAST  0x5A

extern const uint8_t font5x7[FONT_LAST - FONT_FIRST + 1][5];
