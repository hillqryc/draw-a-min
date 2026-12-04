#include <string.h>
#include <stdio.h>
#include <math.h>
#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "pins.h"
#include "tft.h"
#include "buttons.h"
#include "touch.h"
#include "ui.h"
#include "hardware/gpio.h"
#include "ff.h"


// ---------------------------------------------------------------------------
// Standalone test harness for Person 3. The stubs below stand in for the other
// subsystems so the display, buttons, modes and canvas can be tested alone.
// At integration, replace each stub with the real call (see GUIDE.md).
// ---------------------------------------------------------------------------

static int16_t g_wave[256];     // processed wavetable shown on screen

// FatFs filesystem object for SD card
static FATFS sd_fs;

static FRESULT sd_mount_test(void)
{
    FRESULT result = f_mount(&sd_fs, "0:", 1);

    return result;
}

static const char *sd_write_read_test(void)
{
    static const char test_message[] = "SD CARD WORKS!";
    FIL file;
    UINT bytes_written = 0;
    UINT bytes_read = 0;
    char readback[sizeof(test_message)] = {0};

    // Create a new file without overwriting an existing one.
    FRESULT result = f_open(
        &file,
        "0:/sd_test.txt",
        FA_CREATE_NEW | FA_WRITE
    );

    if (result == FR_EXIST) {
        return "TEST FILE EXISTS";
    }

    if (result != FR_OK) {
        return "FILE CREATE FAILED";
    }

    // Write the test message.
    result = f_write(
        &file,
        test_message,
        sizeof(test_message) - 1,
        &bytes_written
    );

    FRESULT close_result = f_close(&file);

    if (result != FR_OK || bytes_written != sizeof(test_message) - 1) {
        return "FILE WRITE FAILED";
    }

    if (close_result != FR_OK) {
        return "FILE CLOSE FAILED";
    }

    // Reopen the file for reading.
    result = f_open(&file, "0:/sd_test.txt", FA_READ);

    if (result != FR_OK) {
        return "FILE REOPEN FAILED";
    }

    // Read the message back.
    result = f_read(
        &file,
        readback,
        sizeof(test_message) - 1,
        &bytes_read
    );

    close_result = f_close(&file);

    if (result != FR_OK || close_result != FR_OK) {
        return "FILE READ FAILED";
    }

    // Compare the saved data with the original message.
    if (bytes_read != sizeof(test_message) - 1 ||
        memcmp(test_message, readback, sizeof(test_message) - 1) != 0) {
        return "VERIFY FAILED";
    }

    return "WRITE/READ PASS";
}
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

    printf("MAIN STARTED\n");
    fflush(stdout);

    // Keep TFT deselected while initializing the SD card.
    gpio_init(TFT_PIN_CS);
    gpio_put(TFT_PIN_CS, 1);
    gpio_set_dir(TFT_PIN_CS, GPIO_OUT);

    // Initialize and mount SD card before TFT uses SPI0.
    //sd_mount_test();

    // Initialize touchscreen
    bool touch_ok = touch_init();

    

    // Initialize buttons and TFT
    buttons_init();
    tft_init();

   

    // Test SD card after TFT initialization.
    // Test SD card after TFT initialization.
    tft_fill_screen(COLOR_BLACK);
    tft_draw_text(10, 10, "TESTING SD CARD...", COLOR_WHITE, COLOR_BLACK, 1);

    FRESULT sd_result = sd_mount_test();

    if (sd_result == FR_OK) {
        DIR dir;
        FILINFO file_info;

        FRESULT dir_result = f_opendir(&dir, "0:/");

        if (dir_result == FR_OK) {
            UINT count = 0;

            while (count < 5) {
                dir_result = f_readdir(&dir, &file_info);

                if (dir_result != FR_OK) {
                    char read_error[32];

                    snprintf(read_error, sizeof(read_error),
                         "READ ERROR: %d", (int)dir_result);

                    tft_draw_text(10, 50, read_error,
                        COLOR_RED, COLOR_BLACK, 1);
                    break;
            }

                if (file_info.fname[0] == '\0') {
                    if (count == 0) {
                        tft_draw_text(10, 50, "DIRECTORY EMPTY",
                                  COLOR_YELLOW, COLOR_BLACK, 1);
                    }
                    break;
                }

                tft_draw_text(
                    10, 50 + (count * 20),
                    file_info.fname,
                    COLOR_WHITE, COLOR_BLACK, 1
                );

                count++;
            }

            f_closedir(&dir);
        } else {
            tft_draw_text(10, 50, "DIR READ FAILED",
                      COLOR_RED, COLOR_BLACK, 1);
        }
    }

    if (sd_result == FR_OK) {
        tft_draw_text(10, 30, "SD MOUNT SUCCESS", COLOR_GREEN, COLOR_BLACK, 1);
    } else {
        char error_text[32];
        snprintf(error_text, sizeof(error_text), "SD ERROR: %d", (int)sd_result);
        tft_draw_text(10, 30, error_text, COLOR_RED, COLOR_BLACK, 1);
    }

    if (sd_result == FR_OK) {
        const char *test_status = sd_write_read_test();

        tft_draw_text(
            10, 90,
            test_status,
            COLOR_GREEN,
            COLOR_BLACK,
            1
        );
    }
    sleep_ms(3000);

    // Initialize UI
    ui_callbacks_t cb = {
        stub_submit,
        stub_play_start,
        stub_play_stop
    };

    ui_init(&cb);

    

    // Show touchscreen initialization status.
    if (touch_ok) {
        tft_draw_text(10, 215, "TOUCH READY",
                      COLOR_GREEN, COLOR_BLACK, 1);
    } else {
        tft_draw_text(10, 215, "TOUCH ERROR",
                      COLOR_RED, COLOR_BLACK, 1);
    }

    absolute_time_t next_ui = get_absolute_time();

    while (true) {
        // Read physical REC, PLAY, and CLEAR button events.
        uint8_t button_events = buttons_poll();

        if (button_events != 0) {
            ui_handle_buttons(button_events);
        }
        // Read real touchscreen coordinates.
        bool down = false;
        int touch_x = 0;
        int touch_y = 0;

        if (touch_ok) {
            if (touch_read(&down, &touch_x, &touch_y)) {
                ui_touch(down, touch_x, touch_y);
            }
        }

        // Update display at 20 Hz.
        if (absolute_time_diff_us(get_absolute_time(), next_ui) <= 0) {
            ui_update();
            next_ui = delayed_by_ms(next_ui, 50);
        }

        tight_loop_contents();
    }
}
