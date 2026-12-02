#include "tft.h"
#include "font5x7.h"
#include <ctype.h>

#define MAX_SCALE 3

// One character cell (6x8 font pixels, scaled) is built here and sent as a
// single window write, so redrawing text in place does not flicker.
static uint16_t s_cell[6 * MAX_SCALE * 8 * MAX_SCALE];

void tft_draw_char(int x, int y, char c, uint16_t fg, uint16_t bg, int scale) {
    if (scale < 1) scale = 1;
    if (scale > MAX_SCALE) scale = MAX_SCALE;

    int ch = toupper((unsigned char)c);
    if (ch < FONT_FIRST || ch > FONT_LAST) ch = ' ';
    const uint8_t *glyph = font5x7[ch - FONT_FIRST];

    const int w = 6 * scale;
    const int h = 8 * scale;
    for (int row = 0; row < h; row++) {
        const int gy = row / scale;
        for (int col = 0; col < w; col++) {
            const int gx = col / scale;
            uint16_t px = bg;
            if (gx < 5 && gy < 7 && ((glyph[gx] >> gy) & 1)) px = fg;
            s_cell[row * w + col] = px;
        }
    }
    tft_blit(x, y, w, h, s_cell);
}

void tft_draw_text(int x, int y, const char *s, uint16_t fg, uint16_t bg, int scale) {
    if (scale < 1) scale = 1;
    if (scale > MAX_SCALE) scale = MAX_SCALE;
    while (*s) {
        tft_draw_char(x, y, *s, fg, bg, scale);
        x += 6 * scale;
        s++;
    }
}
