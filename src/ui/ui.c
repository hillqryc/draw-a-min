#include "ui.h"
#include "buttons.h"
#include "tft.h"
#include "pitch.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#define COL_IDLE  RGB565(64, 64, 64)
#define COL_DRAW  RGB565(180, 0, 0)
#define COL_PLAY  RGB565(0, 140, 0)

#define STATUS_H  24
#define FOOTER_Y  208

static ui_callbacks_t s_cb;
static ui_mode_t s_mode = MODE_IDLE;
static char      s_wave_name[8] = "SINE";
static float     s_hz = 0.0f;

static ui_point_t s_pts[UI_MAX_POINTS];
static uint16_t   s_npts;
static bool       s_pen_down;       // previous touch sample was inside the canvas
static bool       s_pen_lifted;     // next stored point starts a new stroke
static int16_t    s_prev_x, s_prev_y;

// What is currently painted on screen, so ui_update() only redraws changes.
static bool  s_status_dirty = true;
static int   s_drawn_hz = -2;
static char  s_drawn_note[5] = "";

static void canvas_clear(void) {
    tft_fill_rect(CANVAS_X, CANVAS_Y, CANVAS_W, CANVAS_H, COLOR_BLACK);
    tft_draw_rect(CANVAS_X - 1, CANVAS_Y - 1, CANVAS_W + 2, CANVAS_H + 2, COLOR_WHITE);
    tft_fill_rect(CANVAS_X, CANVAS_Y + CANVAS_H / 2, CANVAS_W, 1, COLOR_GRAY);   // zero line
}

static void drawing_reset(void) {
    s_npts = 0;
    s_pen_down = false;
    s_pen_lifted = true;
    canvas_clear();
}

static void set_mode(ui_mode_t m) {
    if (m == s_mode) return;
    s_mode = m;
    s_status_dirty = true;
}

void ui_init(const ui_callbacks_t *cb) {
    if (cb) s_cb = *cb;
    else memset(&s_cb, 0, sizeof(s_cb));
    s_mode = MODE_IDLE;
    s_status_dirty = true;
    s_drawn_hz = -2;
    s_drawn_note[0] = '\0';
    drawing_reset();
}

ui_mode_t ui_mode(void) { return s_mode; }

void ui_handle_buttons(uint8_t m) {
    switch (s_mode) {
    case MODE_IDLE:
        if (m & BTN_MASK(BTN_REC)) {                 // start a new drawing
            drawing_reset();
            set_mode(MODE_DRAW);
        } else if (m & BTN_MASK(BTN_PLAY)) {
            if (s_cb.play_start) s_cb.play_start();
            set_mode(MODE_PLAY);
        }
        break;

    case MODE_DRAW:
        if (m & BTN_MASK(BTN_CLEAR)) {
            drawing_reset();
        } else if (m & BTN_MASK(BTN_REC)) {          // confirm drawing
            if (s_npts >= 2 && s_cb.submit_drawing) s_cb.submit_drawing(s_pts, s_npts);
            set_mode(MODE_IDLE);                     // user presses PLAY when ready
        }
        break;

    case MODE_PLAY:
        if (m & BTN_MASK(BTN_PLAY)) {                // stop
            if (s_cb.play_stop) s_cb.play_stop();
            set_mode(MODE_IDLE);
        } else if (m & BTN_MASK(BTN_REC)) {          // stop and draw a new waveform
            if (s_cb.play_stop) s_cb.play_stop();
            drawing_reset();
            set_mode(MODE_DRAW);
        }
        break;
    }
}

void ui_touch(bool down, int x, int y) {
    if (s_mode != MODE_DRAW) return;

    bool inside = down &&
                  x >= CANVAS_X && x < CANVAS_X + CANVAS_W &&
                  y >= CANVAS_Y && y < CANVAS_Y + CANVAS_H;

    if (!inside) {                                   // release, or finger left canvas
        if (s_pen_down) { s_pen_down = false; s_pen_lifted = true; }
        return;
    }
    if (s_npts >= UI_MAX_POINTS) {
        s_pen_down = false;
        s_pen_lifted = true;
        return;
    }

    int16_t cx = x - CANVAS_X;
    int16_t cy = y - CANVAS_Y;

    if (s_pen_down) {                                // connect to previous sample
        tft_draw_line(CANVAS_X + s_prev_x, CANVAS_Y + s_prev_y, x, y, COLOR_YELLOW);
    } else {
        tft_draw_pixel(x, y, COLOR_YELLOW);
    }

    s_pts[s_npts].x = cx;
    s_pts[s_npts].y = cy;
    s_pts[s_npts].new_stroke = s_pen_lifted;
    s_npts++;

    s_prev_x = cx;
    s_prev_y = cy;
    s_pen_down = true;
    s_pen_lifted = false;
}

void ui_set_pitch(float hz) { s_hz = hz; }

void ui_set_waveform_name(const char *name) {
    size_t i = 0;
    for (; name && name[i] && i < sizeof(s_wave_name) - 1; i++)
        s_wave_name[i] = (char)toupper((unsigned char)name[i]);
    s_wave_name[i] = '\0';
    s_status_dirty = true;
}

void ui_show_waveform(const int16_t wave[256]) {
    canvas_clear();
    const int mid = CANVAS_H / 2;
    int prev_y = 0;
    for (int i = 0; i < 256; i++) {
        int y = mid - ((int)wave[i] * (mid - 1)) / 32768;
        if (i == 0) tft_draw_pixel(CANVAS_X, CANVAS_Y + y, COLOR_GREEN);
        else        tft_draw_line(CANVAS_X + i - 1, CANVAS_Y + prev_y, CANVAS_X + i, CANVAS_Y + y, COLOR_GREEN);
        prev_y = y;
    }
}

static void draw_status_bar(void) {
    uint16_t c = (s_mode == MODE_IDLE) ? COL_IDLE
               : (s_mode == MODE_DRAW) ? COL_DRAW : COL_PLAY;
    const char *mode = (s_mode == MODE_IDLE) ? "IDLE"
                     : (s_mode == MODE_DRAW) ? "DRAW" : "PLAY";
    char buf[24];

    tft_fill_rect(0, 0, tft_width(), STATUS_H, c);
    snprintf(buf, sizeof buf, "MODE %s", mode);
    tft_draw_text(8, 4, buf, COLOR_WHITE, c, 2);
    snprintf(buf, sizeof buf, "WAVE %-6s", s_wave_name);
    tft_draw_text(180, 4, buf, COLOR_WHITE, c, 2);
}

static void draw_pitch_fields(int hz_int, const char *note) {
    char buf[24];
    if (hz_int > 0) snprintf(buf, sizeof buf, "FREQ %4d HZ", hz_int);
    else            snprintf(buf, sizeof buf, "FREQ  --- HZ");
    tft_draw_text(8, FOOTER_Y, buf, COLOR_WHITE, COLOR_BLACK, 2);

    snprintf(buf, sizeof buf, "NOTE %-4s", note);
    tft_draw_text(176, FOOTER_Y, buf, COLOR_WHITE, COLOR_BLACK, 2);
}

void ui_update(void) {
    if (s_status_dirty) {
        draw_status_bar();
        s_status_dirty = false;
    }

    int hz_int = (s_hz >= 1.0f) ? (int)lroundf(s_hz) : 0;
    char note[5];
    pitch_note_name(s_hz, note, sizeof note);

    if (hz_int != s_drawn_hz || strcmp(note, s_drawn_note) != 0) {
        draw_pitch_fields(hz_int, note);
        s_drawn_hz = hz_int;
        strcpy(s_drawn_note, note);
    }
}
