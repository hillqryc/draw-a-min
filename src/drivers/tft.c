#include "tft.h"
#include "pins.h"
#include "pico/stdlib.h"
#include "hardware/spi.h"
#include "hardware/gpio.h"

#define ILI_SWRESET 0x01
#define ILI_SLPOUT  0x11
#define ILI_DISPON  0x29
#define ILI_CASET   0x2A
#define ILI_PASET   0x2B
#define ILI_RAMWR   0x2C
#define ILI_MADCTL  0x36

#define MADCTL_MY  0x80
#define MADCTL_MX  0x40
#define MADCTL_MV  0x20
#define MADCTL_BGR 0x08

static int s_w = 240;
static int s_h = 320;

static inline void cs_low(void)  { gpio_put(TFT_PIN_CS, 0); }
static inline void cs_high(void) { gpio_put(TFT_PIN_CS, 1); }

static void write_cmd(uint8_t cmd) {
    gpio_put(TFT_PIN_DC, 0);
    spi_write_blocking(TFT_SPI_INST, &cmd, 1);
    gpio_put(TFT_PIN_DC, 1);
}

static void write_data(const uint8_t *data, size_t len) {
    spi_write_blocking(TFT_SPI_INST, data, len);
}

// Sends one command followed by its parameter bytes as a single CS-framed transaction.
static void send(uint8_t cmd, const uint8_t *params, size_t n) {
    cs_low();
    write_cmd(cmd);
    if (n) write_data(params, n);
    cs_high();
}

#define SEND(cmd, ...)                                    \
    do {                                                  \
        const uint8_t p_[] = {__VA_ARGS__};               \
        send((cmd), p_, sizeof(p_));                      \
    } while (0)

void tft_set_rotation(uint8_t rotation) {
    uint8_t m;
    switch (rotation & 3) {
        case 0:  m = MADCTL_MX | MADCTL_BGR; s_w = 240; s_h = 320; break;
        case 1:  m = MADCTL_MV | MADCTL_BGR; s_w = 320; s_h = 240; break;
        case 2:  m = MADCTL_MY | MADCTL_BGR; s_w = 240; s_h = 320; break;
        default: m = MADCTL_MX | MADCTL_MY | MADCTL_MV | MADCTL_BGR; s_w = 320; s_h = 240; break;
    }
    SEND(ILI_MADCTL, m);
}

int tft_width(void)  { return s_w; }
int tft_height(void) { return s_h; }

void tft_init(void) {
    spi_init(TFT_SPI_INST, TFT_SPI_BAUD);
    spi_set_format(TFT_SPI_INST, 8, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);
    gpio_set_function(TFT_PIN_SCK,  GPIO_FUNC_SPI);
    gpio_set_function(TFT_PIN_MOSI, GPIO_FUNC_SPI);

    gpio_init(TFT_PIN_CS);  gpio_set_dir(TFT_PIN_CS, GPIO_OUT);  gpio_put(TFT_PIN_CS, 1);
    gpio_init(TFT_PIN_DC);  gpio_set_dir(TFT_PIN_DC, GPIO_OUT);  gpio_put(TFT_PIN_DC, 1);
    gpio_init(TFT_PIN_RST); gpio_set_dir(TFT_PIN_RST, GPIO_OUT); gpio_put(TFT_PIN_RST, 1);

    // The microSD socket shares this bus: keep its CS deasserted.
    gpio_init(SD_PIN_CS);   gpio_set_dir(SD_PIN_CS, GPIO_OUT);   gpio_put(SD_PIN_CS, 1);

    // Hardware reset
    gpio_put(TFT_PIN_RST, 0); sleep_ms(20);
    gpio_put(TFT_PIN_RST, 1); sleep_ms(150);

    // Standard ILI9341 init sequence (same values as the Adafruit library).
    SEND(0xEF, 0x03, 0x80, 0x02);
    SEND(0xCF, 0x00, 0xC1, 0x30);
    SEND(0xED, 0x64, 0x03, 0x12, 0x81);
    SEND(0xE8, 0x85, 0x00, 0x78);
    SEND(0xCB, 0x39, 0x2C, 0x00, 0x34, 0x02);
    SEND(0xF7, 0x20);
    SEND(0xEA, 0x00, 0x00);
    SEND(0xC0, 0x23);
    SEND(0xC1, 0x10);
    SEND(0xC5, 0x3E, 0x28);
    SEND(0xC7, 0x86);
    SEND(0x3A, 0x55);                 // 16-bit RGB565 pixels
    SEND(0xB1, 0x00, 0x18);
    SEND(0xB6, 0x08, 0x82, 0x27);
    SEND(0xF2, 0x00);
    SEND(0x26, 0x01);
    SEND(0xE0, 0x0F, 0x31, 0x2B, 0x0C, 0x0E, 0x08, 0x4E, 0xF1, 0x37, 0x07, 0x10, 0x03, 0x0E, 0x09, 0x00);
    SEND(0xE1, 0x00, 0x0E, 0x14, 0x03, 0x11, 0x07, 0x31, 0xC1, 0x48, 0x08, 0x0F, 0x0C, 0x31, 0x36, 0x0F);

    send(ILI_SLPOUT, NULL, 0);
    sleep_ms(120);
    send(ILI_DISPON, NULL, 0);
    sleep_ms(20);

    tft_set_rotation(1);              // landscape, 320x240
    tft_fill_screen(COLOR_BLACK);
}

static void set_window(int x0, int y0, int x1, int y1) {
    // Caller holds CS low.
    uint8_t col[4] = {x0 >> 8, x0 & 0xFF, x1 >> 8, x1 & 0xFF};
    uint8_t row[4] = {y0 >> 8, y0 & 0xFF, y1 >> 8, y1 & 0xFF};
    write_cmd(ILI_CASET); write_data(col, 4);
    write_cmd(ILI_PASET); write_data(row, 4);
    write_cmd(ILI_RAMWR);
}

void tft_fill_rect(int x, int y, int w, int h, uint16_t color) {
    if (w <= 0 || h <= 0) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > s_w) w = s_w - x;
    if (y + h > s_h) h = s_h - y;
    if (w <= 0 || h <= 0) return;

    static uint8_t buf[512];          // 256 pixels per burst
    const uint8_t hi = color >> 8, lo = color & 0xFF;
    for (int i = 0; i < (int)sizeof(buf); i += 2) { buf[i] = hi; buf[i + 1] = lo; }

    uint32_t remaining = (uint32_t)w * (uint32_t)h;
    cs_low();
    set_window(x, y, x + w - 1, y + h - 1);
    while (remaining) {
        uint32_t n = remaining > 256 ? 256 : remaining;
        write_data(buf, n * 2);
        remaining -= n;
    }
    cs_high();
}

void tft_fill_screen(uint16_t color) { tft_fill_rect(0, 0, s_w, s_h, color); }

void tft_draw_pixel(int x, int y, uint16_t color) { tft_fill_rect(x, y, 1, 1, color); }



void tft_draw_line(int x0, int y0, int x1, int y1, uint16_t color) {
    int dx = x1 > x0 ? x1 - x0 : x0 - x1;
    int dy = y1 > y0 ? y1 - y0 : y0 - y1;

    int sx = x0 < x1 ? 1 : -1;
    int sy = y0 < y1 ? 1 : -1;

    int err = dx - dy;

    // If the line is more horizontal, group pixels into horizontal spans.
    if (dx >= dy) {
        int run_y = y0;
        int run_x0 = x0;
        int run_x1 = x0;

        for (;;) {
            // If y changed, finish the previous horizontal span.
            if (y0 != run_y) {
                int left = run_x0 < run_x1 ? run_x0 : run_x1;
                int right = run_x0 > run_x1 ? run_x0 : run_x1;

                tft_fill_rect(left, run_y, right - left + 1, 1, color);

                // Start a new span.
                run_y = y0;
                run_x0 = x0;
                run_x1 = x0;
            } else {
                run_x1 = x0;
            }

            if (x0 == x1 && y0 == y1) break;

            int e2 = 2 * err;

            if (e2 > -dy) {
                err -= dy;
                x0 += sx;
            }

            if (e2 < dx) {
                err += dx;
                y0 += sy;
            }
        }

        // Draw the final horizontal span.
        int left = run_x0 < run_x1 ? run_x0 : run_x1;
        int right = run_x0 > run_x1 ? run_x0 : run_x1;

        tft_fill_rect(left, run_y, right - left + 1, 1, color);
    }

    // If the line is more vertical, group pixels into vertical spans.
    else {
        int run_x = x0;
        int run_y0 = y0;
        int run_y1 = y0;

        for (;;) {
            // If x changed, finish the previous vertical span.
            if (x0 != run_x) {
                int top = run_y0 < run_y1 ? run_y0 : run_y1;
                int bottom = run_y0 > run_y1 ? run_y0 : run_y1;

                tft_fill_rect(run_x, top, 1, bottom - top + 1, color);

                // Start a new span.
                run_x = x0;
                run_y0 = y0;
                run_y1 = y0;
            } else {
                run_y1 = y0;
            }

            if (x0 == x1 && y0 == y1) break;

            int e2 = 2 * err;

            if (e2 > -dy) {
                err -= dy;
                x0 += sx;
            }

            if (e2 < dx) {
                err += dx;
                y0 += sy;
            }
        }

        // Draw the final vertical span.
        int top = run_y0 < run_y1 ? run_y0 : run_y1;
        int bottom = run_y0 > run_y1 ? run_y0 : run_y1;

        tft_fill_rect(run_x, top, 1, bottom - top + 1, color);
    }
}


void tft_draw_rect(int x, int y, int w, int h, uint16_t color) {
    tft_fill_rect(x, y, w, 1, color);
    tft_fill_rect(x, y + h - 1, w, 1, color);
    tft_fill_rect(x, y, 1, h, color);
    tft_fill_rect(x + w - 1, y, 1, h, color);
}

// Copies a w*h block of RGB565 pixels (row by row) into the window at x,y.
// The block must lie fully on screen; otherwise nothing is drawn.
void tft_blit(int x, int y, int w, int h, const uint16_t *px) {
    if (w <= 0 || h <= 0 || x < 0 || y < 0 || x + w > s_w || y + h > s_h) return;

    uint8_t buf[512];
    uint32_t remaining = (uint32_t)w * (uint32_t)h;
    cs_low();
    set_window(x, y, x + w - 1, y + h - 1);
    while (remaining) {
        uint32_t n = remaining > 256 ? 256 : remaining;
        for (uint32_t i = 0; i < n; i++) {
            buf[2 * i]     = px[i] >> 8;
            buf[2 * i + 1] = px[i] & 0xFF;
        }
        write_data(buf, n * 2);
        px += n;
        remaining -= n;
    }
    cs_high();
}
