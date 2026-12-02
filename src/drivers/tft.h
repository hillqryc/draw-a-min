#pragma once
#include <stdint.h>

// RGB565 helper
#define RGB565(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))

#define COLOR_BLACK   0x0000
#define COLOR_WHITE   0xFFFF
#define COLOR_RED     RGB565(255, 0, 0)
#define COLOR_GREEN   RGB565(0, 255, 0)
#define COLOR_BLUE    RGB565(0, 0, 255)
#define COLOR_YELLOW  RGB565(255, 255, 0)
#define COLOR_GRAY    RGB565(96, 96, 96)

void tft_init(void);

// 0/2 = portrait (240x320), 1/3 = landscape (320x240)
void tft_set_rotation(uint8_t rotation);
int  tft_width(void);
int  tft_height(void);

void tft_fill_screen(uint16_t color);
void tft_fill_rect(int x, int y, int w, int h, uint16_t color);
void tft_draw_pixel(int x, int y, uint16_t color);
void tft_draw_line(int x0, int y0, int x1, int y1, uint16_t color);
void tft_draw_rect(int x, int y, int w, int h, uint16_t color);
void tft_blit(int x, int y, int w, int h, const uint16_t *pixels);

// Text (5x7 font in a 6x8 cell, scale 1..3). Opaque: the background color is
// painted too, so text can be redrawn in place without clearing first.
// Lowercase letters are shown as uppercase.
void tft_draw_char(int x, int y, char c, uint16_t fg, uint16_t bg, int scale);
void tft_draw_text(int x, int y, const char *s, uint16_t fg, uint16_t bg, int scale);
