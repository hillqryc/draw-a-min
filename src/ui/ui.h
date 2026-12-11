#pragma once
#include <stdint.h>
#include <stdbool.h>

//UI modes
#define MODE_IDLE 0
#define MODE_DRAW 1
#define MODE_PLAY 2
#define MODE_LIBRARY 3
#define MODE_SONGS 4
#define MODE_SONG 5
#define MODE_KEY 6

//canvas dimensions
#define CANVAS_X 32
#define CANVAS_Y 32
#define CANVAS_W 256
#define CANVAS_H 126
#define UI_MAX_POINTS 1024

//shared arrays
extern int16_t ui_point_x[UI_MAX_POINTS];
extern int16_t ui_point_y[UI_MAX_POINTS];
extern bool ui_new_stroke[UI_MAX_POINTS];
extern uint16_t ui_point_count;
extern int16_t ui_wave[256];
extern int16_t ui_preview_samples[256];
extern int ui_library[100];
extern char ui_wave_name[8];
extern char ui_sd_status[24];
extern char ui_filename[24];

void ui_init(void);
int ui_mode(void);
void ui_song_finished(void);
void ui_handle_buttons(uint8_t press_mask);
void ui_touch(bool down, int x, int y);
void ui_set_pitch(float hz);
void ui_set_waveform_name(void);
void ui_show_waveform(void);
void ui_update(void);
void ui_set_sd_status(void);
void ui_set_library(int count);
void ui_set_wave_saved(bool saved);
void ui_show_save_confirmation(void);
//application functions

//application functions
void app_song_stop(void);
void app_play_stop(void);
void app_play_start(void);
void app_submit_drawing(void);

bool app_remove(int number);
bool app_load(int number);
bool app_preview(int number);

void app_song_select(int number);
void app_song_start(void);
void app_save(void);
void app_scan(void);
//Key/scale selection from the TFT screen.
void app_key_step(int delta);
void app_key_mode(int minor);
void app_key_spelling(int flats);
int app_key_is_minor(void);
int app_key_uses_flats(void);
void app_key_label(char out[16]);
int app_key_note_label(float hz, char out[5]);
