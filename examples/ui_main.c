#include <stdio.h>
#include <math.h>
#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "pins.h"
#include "tft.h"
#include "buttons.h"
#include "ui.h"



// ---------------------------------------------------------------------------
// Standalone test harness for Person 3. The stubs below stand in for the other
// subsystems so the display, buttons, modes and canvas can be tested alone.
// At integration, replace each stub with the real call (see GUIDE.md).
// ---------------------------------------------------------------------------

static int16_t g_wave[256];     // processed wavetable shown on screen

static void make_sine(void) {
    for (int i = 0; i < 256; i++)
        g_wave[i] = (int16_t)(sinf(6.2831853f * (float)i / 256.0f) * 30000.0f);
}

// STUB for Person 2: real code interpolates the drawing into a 256-sample
// wavetable and hands the result back. This version only keeps the last y seen
// in each column so the waveform display can be tested.
static void stub_submit(const ui_point_t *pts, uint16_t n) {
    const int mid = CANVAS_H / 2;
    int16_t col[256];
    bool have[256] = {false};
    for (uint16_t i = 0; i < n; i++) {
        if (pts[i].x >= 0 && pts[i].x < 256) { col[pts[i].x] = pts[i].y; have[pts[i].x] = true; }
    }
    int first = -1;
    for (int i = 0; i < 256; i++) if (have[i]) { first = i; break; }
    if (first < 0) return;
    int last = col[first];
    for (int i = 0; i < 256; i++) {
        if (have[i]) last = col[i];
        int v = (mid - last) * 32767 / mid;
        if (v > 32767) v = 32767;
        if (v < -32767) v = -32767;
        g_wave[i] = (int16_t)v;
    }
    ui_show_waveform(g_wave);
    ui_set_waveform_name("CUSTOM");
    printf("submit %u points\n", n);
}

// STUBS for Person 1: real code starts and stops PWM wavetable playback.
static void stub_play_start(void) { printf("play start\n"); }
static void stub_play_stop(void)  { printf("play stop\n"); }

static void display_selftest(void) {
    tft_fill_screen(COLOR_RED);   sleep_ms(300);
    tft_fill_screen(COLOR_GREEN); sleep_ms(300);
    tft_fill_screen(COLOR_BLUE);  sleep_ms(300);
    tft_fill_screen(COLOR_BLACK);
    tft_draw_rect(10, 10, 100, 60, COLOR_WHITE);
    tft_draw_line(0, 0, tft_width() - 1, tft_height() - 1, COLOR_YELLOW);
    tft_draw_pixel(160, 120, COLOR_WHITE);
    tft_draw_text(10, 100, "HELLO 440 HZ A4", COLOR_WHITE, COLOR_BLACK, 2);
    sleep_ms(1500);
    for (uint8_t r = 0; r < 4; r++) {          // orientation test
        tft_set_rotation(r);
        tft_fill_screen(COLOR_BLACK);
        tft_fill_rect(0, 0, 40, 40, COLOR_RED);  // marks the top-left corner
        tft_draw_text(50, 10, "TOP LEFT IS RED", COLOR_WHITE, COLOR_BLACK, 1);
        sleep_ms(900);
    }
    tft_set_rotation(1);
    tft_fill_screen(COLOR_BLACK);
}
static void touch_i2c_test(void) {
    printf("\nTouchscreen I2C test\n");

    i2c_init(i2c0, 100 * 1000);

    gpio_set_function(I2C_PIN_SDA, GPIO_FUNC_I2C);
    gpio_set_function(I2C_PIN_SCL, GPIO_FUNC_I2C);

    gpio_pull_up(I2C_PIN_SDA);
    gpio_pull_up(I2C_PIN_SCL);

    sleep_ms(100);

    uint8_t data;
    int result = i2c_read_blocking(i2c0, 0x38, &data, 1, false);

    if (result == 1) {
        printf("Touchscreen detected at 0x38\n");
        printf("First register byte: 0x%02X\n", data);
    } else {
        printf("No response from touchscreen at 0x38\n");
    }
}
int main(void) {
    stdio_init_all();
    
    sleep_ms(2000);

    touch_i2c_test();
    buttons_init();
    tft_init();
    display_selftest();

    make_sine();
    ui_callbacks_t cb = {stub_submit, stub_play_start, stub_play_stop};
    ui_init(&cb);
    ui_show_waveform(g_wave);
    ui_set_waveform_name("SINE");

#ifdef SIM_TOUCH
    int sim_t = 1000;                      // 1000 = idle; 0..255 = drawing a stroke
    ui_mode_t prev_mode = ui_mode();
    absolute_time_t next_sim = get_absolute_time();
#endif

    absolute_time_t next_ui = get_absolute_time();
    while (true) {
        uint8_t pressed = buttons_poll();
        if (pressed) {
            printf("buttons: REC=%d PLAY=%d CLEAR=%d\n",
                   !!(pressed & BTN_MASK(BTN_REC)),
                   !!(pressed & BTN_MASK(BTN_PLAY)),
                   !!(pressed & BTN_MASK(BTN_CLEAR)));
            ui_handle_buttons(pressed);
        }

        // TODO (Person 2): call ui_touch(down, x, y) for every touch sample, and
        // ui_set_pitch(hz) whenever the distance-to-pitch result changes.

#ifdef SIM_TOUCH
        // Fake touch stroke (a sine) every time DRAW mode is entered, and a
        // fake pitch sweep while in PLAY mode, to test without Person 2's code.
        if (ui_mode() != prev_mode) {
            prev_mode = ui_mode();
            sim_t = (prev_mode == MODE_DRAW) ? 0 : 1000;
        }
        if (absolute_time_diff_us(get_absolute_time(), next_sim) <= 0) {
            next_sim = delayed_by_ms(next_sim, 10);
            if (sim_t < 256) {
                int y = CANVAS_Y + CANVAS_H / 2 - (int)(sinf(6.2831853f * sim_t / 256.0f) * 60.0f);
                ui_touch(true, CANVAS_X + sim_t, y);
                sim_t++;
            } else if (sim_t == 256) {
                ui_touch(false, 0, 0);
                sim_t = 1000;
            }
            if (ui_mode() == MODE_PLAY) {
                static float phase = 0.0f;
                phase += 0.003f; if (phase > 2.0f) phase = 0.0f;
                ui_set_pitch(220.0f * powf(2.0f, phase));      // 220 Hz .. 880 Hz
            } else {
                ui_set_pitch(0.0f);
            }
        }
#endif

        if (absolute_time_diff_us(get_absolute_time(), next_ui) <= 0) {
            ui_update();
            next_ui = delayed_by_ms(next_ui, 50);   // 20 Hz
        }
        tight_loop_contents();
    }
}

