#pragma once
#include <stdint.h>
#include <stdbool.h>

typedef enum { MODE_IDLE = 0, MODE_DRAW, MODE_PLAY } ui_mode_t;

// Screen is used in landscape (320x240). The drawing canvas is 256 px wide so
// that one x column equals one wavetable sample index; y is amplitude.
#define CANVAS_X 32
#define CANVAS_Y 40
#define CANVAS_W 256
#define CANVAS_H 160

#define UI_MAX_POINTS 1024

// Point in canvas coordinates: x 0..255, y 0..CANVAS_H-1 (0 = top).
typedef struct {
    int16_t x;
    int16_t y;
    bool    new_stroke;   // true = pen was lifted before this point
} ui_point_t;

// Hooks into the other subsystems. Any pointer may be NULL while testing alone.
typedef struct {
    void (*submit_drawing)(const ui_point_t *pts, uint16_t count);  // -> Person 2
    void (*play_start)(void);                                       // -> Person 1
    void (*play_stop)(void);                                        // -> Person 1
} ui_callbacks_t;

void      ui_init(const ui_callbacks_t *cb);
ui_mode_t ui_mode(void);                 // Person 4 reads this for 7-segment / RGB status

// Inputs
void ui_handle_buttons(uint8_t press_mask);   // bitmask from buttons_poll()
void ui_touch(bool down, int x, int y);       // screen coordinates, from Person 2
void ui_set_pitch(float hz);                  // current pitch, from Person 2 (0 = none)
void ui_set_waveform_name(const char *name);  // e.g. "SINE", "CUSTOM" (max 6 chars shown)
void ui_show_waveform(const int16_t wave[256]);  // processed wavetable, from Person 2

// Call at about 20 Hz. Redraws only the parts of the screen that changed.
void ui_update(void);
