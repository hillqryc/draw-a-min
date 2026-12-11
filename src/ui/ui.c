#include "ui.h"
#include "buttons.h"
#include "tft.h"
#include "pitch.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

//mode colors
#define COL_IDLE  RGB565(64, 64, 64)
#define COL_DRAW  RGB565(180, 0, 0)
#define COL_PLAY  RGB565(0, 140, 0)

#define STATUS_H  24
#define FOOTER_Y  164


//shared arrays
int16_t ui_wave[256];
int16_t ui_preview_samples[256];
char ui_wave_name[8] = "SINE";
char ui_sd_status[24] = "SD NOT READY";
char ui_filename[24];
int ui_library[100];
static int library_count, page, selected;
static bool touch_held;
static bool wave_saved;
static bool save_popup;
static bool delete_popup;
static int key_return_mode = MODE_IDLE;

static void draw_delete_popup(void);


static void draw_controls(void);
static void draw_library(void);
static void home(void);
static void draw_songs(void);
static void draw_key_menu(void);
static void leave_key_menu(void);
static void song_screen(void);

static int s_mode = MODE_IDLE;

static float s_hz = 0.0f;
static int current_song = 0;

//drawing points
int16_t ui_point_x[UI_MAX_POINTS];
int16_t ui_point_y[UI_MAX_POINTS];
bool ui_new_stroke[UI_MAX_POINTS];
uint16_t ui_point_count;
static bool s_pen_down;
static bool s_pen_lifted;
static int16_t s_prev_x, s_prev_y;

//track displayed values
static bool s_status_dirty = true;
static int s_drawn_hz = -2;
static char s_drawn_note[5] = "";

//clear canvas
static void canvas_clear(void){
    tft_fill_rect(CANVAS_X, CANVAS_Y,
                  CANVAS_W, CANVAS_H, COLOR_BLACK);

    tft_draw_rect(CANVAS_X - 1, CANVAS_Y - 1,
                  CANVAS_W + 2, CANVAS_H + 2, COLOR_WHITE);

    tft_fill_rect(CANVAS_X, CANVAS_Y + CANVAS_H / 2,
                  CANVAS_W, 1, COLOR_GRAY);


}

static void drawing_reset(void){
    ui_point_count = 0;
    s_pen_down = false;
    s_pen_lifted = true;
    canvas_clear();
}

//change mode
static void set_mode(int m){
    if (m == s_mode) return;

    s_mode = m;
    s_status_dirty = true;

    if (m == MODE_DRAW){
        wave_saved = false;

        if (!strcmp(ui_sd_status, "SAVED") ||
            !strcmp(ui_sd_status, "LOADED") ||
            !strncmp(ui_sd_status, "SAVED", 5)){
            snprintf(ui_sd_status, sizeof(ui_sd_status), "SD READY");
        }
    }

    if (m != MODE_LIBRARY &&
        m != MODE_SONGS &&
        m != MODE_SONG){
        draw_controls();
    }
}

//initialize UI
void ui_init(void){

    s_mode = MODE_IDLE;
    wave_saved = false;
    save_popup = false;
    delete_popup = false;
    touch_held = false;

    s_status_dirty = true;
    s_drawn_hz = -2;
    s_drawn_note[0] = '\0';

    tft_fill_screen(COLOR_BLACK);
    drawing_reset();
    draw_controls();
}

int ui_mode(void){
    return s_mode;
}

//handle physical buttons
void ui_handle_buttons(uint8_t m){
    if (save_popup || delete_popup) return;
    if (s_mode == MODE_KEY){
        if (m & BTN_MASK(BTN_CLEAR)) leave_key_menu();
        return;
    }

    if (s_mode == MODE_SONG){
        if (m & (BTN_MASK(BTN_PLAY) |
                 BTN_MASK(BTN_CLEAR) |
                 BTN_MASK(BTN_REC))){

            app_song_stop();
            ui_song_finished();
        }
        return;
    }

    if (s_mode == MODE_SONGS){
        if (m & BTN_MASK(BTN_CLEAR)) home();
        return;
    }

    if (s_mode == MODE_LIBRARY){
        if (m & BTN_MASK(BTN_CLEAR)) home();
        return;
    }

    //clear drawing and stop playback
    if (m & BTN_MASK(BTN_CLEAR)){
        if (s_mode == MODE_PLAY){
            app_play_stop();
        }

        drawing_reset();
        set_mode(MODE_DRAW);
        return;
    }

    if (s_mode == MODE_IDLE){
        if (m & BTN_MASK(BTN_REC)){
            drawing_reset();
            set_mode(MODE_DRAW);
        }
        else if (m & BTN_MASK(BTN_PLAY)){
            app_play_start();
            set_mode(MODE_PLAY);
        }
    }

    else if (s_mode == MODE_DRAW){
        if (m & BTN_MASK(BTN_REC)){
            if (ui_point_count < 2) return;

            app_submit_drawing();

            set_mode(MODE_IDLE);
        }
    }

    else if (s_mode == MODE_PLAY){
        if (m & BTN_MASK(BTN_PLAY)){
            app_play_stop();
            set_mode(MODE_IDLE);
        }
        else if (m & BTN_MASK(BTN_REC)){
            app_play_stop();

            drawing_reset();
            set_mode(MODE_DRAW);
        }
    }
}

//handle touchscreen
void ui_touch(bool down, int x, int y){
    //check for new touch
    bool fresh = down && !touch_held;
    touch_held = down;

    //save confirmation
    if (save_popup){
        if (fresh &&
            x >= 110 && x < 210 &&
            y >= 129 && y < 161){

            save_popup = false;
            home();
        }
        return;
    }

    //delete confirmation
    if (delete_popup){
        if (fresh && y >= 129 && y < 161){
            if (x >= 40 && x < 150){
                delete_popup = false;
                draw_library();
            }
            else if (x >= 170 && x < 280){
                delete_popup = false;

                if (selected >= 0 &&
                    selected < library_count){

                    if (app_remove(ui_library[selected])){
                        page = 0;
                        selected = library_count ? 0 : -1;
                        ui_set_wave_saved(false);
                    }
                }

                draw_library();
            }
        }
        return;
    }

    //Handle scale selection without opening new hardware inputs.
    if (s_mode == MODE_KEY){
        if (!fresh) return;
        if ((y < 34 && x >= 260) || (y >= 207 && x >= 76 && x < 244)){
            leave_key_menu();
        } else if (y >= 42 && y < 96){
            if (x < 76) app_key_step(-1);
            else if (x >= 244) app_key_step(1);
            else return;
            draw_key_menu();
        } else if (y >= 110 && y < 150){
            app_key_mode(x >= 160);
            draw_key_menu();
        } else if (y >= 158 && y < 198){
            app_key_spelling(x >= 160);
            draw_key_menu();
        }
        return;
    }

    //song selection
    if (s_mode == MODE_SONGS){
        if (!fresh) return;

        if (x >= 8 && x < 312 &&
            y >= 190 && y < 224){

            set_mode(MODE_LIBRARY);
            draw_library();
        }

        else if (x >= 8 && x < 312 &&
                 y >= 42 && y < 82){

            current_song = 0;
            app_song_select(0);

            {
                set_mode(MODE_SONG);
                song_screen();
                app_song_start();
            }
        }

        else if (x >= 8 && x < 312 &&
                 y >= 92 && y < 132){

            current_song = 1;
            app_song_select(1);

            {
                set_mode(MODE_SONG);
                song_screen();
                app_song_start();
            }
        }

        return;
    }

    //song playback controls
    if (s_mode == MODE_SONG){
        if (fresh && y >= 184 && y < 218){
            if (x < 160){
                app_song_stop();
                ui_song_finished();
            }
            else{
                app_song_start();
            }
        }
        return;
    }

    //waveform library
    if (s_mode == MODE_LIBRARY){
        if (!fresh) return;

        if (y < 34 && x >= 220){
            set_mode(MODE_SONGS);
            draw_songs();
            return;
        }

        if (y >= 42 && y < 182){
            int row = (y - 42) / 35;
            int index = page * 4 + row;

            if (index < library_count){
                selected = index;
            }

            draw_library();
        }

        else if (y >= 190 && y < 230){
            if (x < 80){
                home();
            }

            else if (x < 160){
                if (selected >= 0 &&
                    selected < library_count &&
                    app_load(ui_library[selected])){

                    home();
                }
                else{
                    draw_library();
                }
            }

            else if (x < 240){
                if (selected >= 0 &&
                    selected < library_count){

                    draw_delete_popup();
                }
            }

            else if (library_count > 0){
                //wrap to first page
                page = (page + 1) %
                       ((library_count + 3) / 4);

                selected = page * 4;
                draw_library();
            }
        }

        return;
    }

    //Home screen has three equal-width buttons: SAVE, LIBRARY, KEY.
    if (fresh && y >= 184 && y < 218){
        if (x >= 8 && x < 104){
            if (s_mode == MODE_IDLE && !wave_saved) app_save();
        }
        else if (x >= 112 && x < 208){
            if (s_mode == MODE_PLAY) app_play_stop();
            if (s_mode == MODE_DRAW && ui_point_count >= 2) app_submit_drawing();
            set_mode(MODE_LIBRARY);
            app_scan();
            page = 0;
            selected = library_count ? 0 : -1;
            draw_library();
        }
        else if (x >= 216 && x < 312){
            //Only open from IDLE/PLAY to preserve an unfinished drawing.
            if (s_mode == MODE_IDLE || s_mode == MODE_PLAY){
                key_return_mode = s_mode;
                s_mode = MODE_KEY;
                draw_key_menu();
            }
        }
        return;
    }

    if (s_mode != MODE_DRAW) return;

    //waveform drawing
    bool inside = down &&
                  x >= CANVAS_X &&
                  x < CANVAS_X + CANVAS_W &&
                  y >= CANVAS_Y &&
                  y < CANVAS_Y + CANVAS_H;

    //end current stroke
    if (!inside){
        if (s_pen_down){
            s_pen_down = false;
            s_pen_lifted = true;
        }
        return;
    }

    //check point limit
    if (ui_point_count >= UI_MAX_POINTS){
        s_pen_down = false;
        s_pen_lifted = true;
        return;
    }

    //convert to canvas coordinates
    int16_t cx = x - CANVAS_X;
    int16_t cy = y - CANVAS_Y;

    if (s_pen_down){
        tft_draw_line(
            CANVAS_X + s_prev_x,
            CANVAS_Y + s_prev_y,
            x, y, COLOR_YELLOW
        );
    }
    else{
        tft_draw_pixel(x, y, COLOR_YELLOW);
    }

    //save drawing point
    ui_point_x[ui_point_count] = cx;
    ui_point_y[ui_point_count] = cy;
    ui_new_stroke[ui_point_count] = s_pen_lifted;

    ui_point_count++;

    s_prev_x = cx;
    s_prev_y = cy;
    s_pen_down = true;
    s_pen_lifted = false;
}

void ui_set_pitch(float hz){
    s_hz = hz;
}

void ui_set_waveform_name(void){
    for (int i = 0; i < 7 && ui_wave_name[i]; i++){
        ui_wave_name[i] = (char)toupper((unsigned char)ui_wave_name[i]);
    }
    ui_wave_name[7] = '\0';
    s_status_dirty = true;
}

//display waveform
void ui_show_waveform(void){

    if (s_mode == MODE_LIBRARY ||
        s_mode == MODE_SONGS ||
        s_mode == MODE_KEY) return;

    canvas_clear();

    //scale samples to canvas height
    const int mid = CANVAS_H / 2;
    int prev_y = 0;

    for (int i = 0; i < 256; i++){
        int y = mid -
                ((int)ui_wave[i] * (mid - 1)) / 32768;

        if (i == 0){
            tft_draw_pixel(
                CANVAS_X,
                CANVAS_Y + y,
                COLOR_GREEN
            );
        }
        else{
            tft_draw_line(
                CANVAS_X + i - 1,
                CANVAS_Y + prev_y,
                CANVAS_X + i,
                CANVAS_Y + y,
                COLOR_GREEN
            );
        }

        prev_y = y;
    }
}

//draw mode and waveform name
static void draw_status_bar(void){
    uint16_t c;
    char mode[5];

    if (s_mode == MODE_IDLE){
        c = COL_IDLE;
        snprintf(mode, sizeof(mode), "IDLE");
    }
    else if (s_mode == MODE_DRAW){
        c = COL_DRAW;
        snprintf(mode, sizeof(mode), "DRAW");
    }
    else if (s_mode == MODE_SONG){
        c = COL_PLAY;
        snprintf(mode, sizeof(mode), "SONG");
    }
    else{
        c = COL_PLAY;
        snprintf(mode, sizeof(mode), "PLAY");
    }

    char buf[24];

    tft_fill_rect(0, 0, tft_width(), STATUS_H, c);

    snprintf(buf, sizeof(buf), "MODE %s", mode);
    tft_draw_text(8, 4, buf, COLOR_WHITE, c, 2);

    snprintf(buf, sizeof(buf), "WAVE %-6s", ui_wave_name);
    tft_draw_text(174, 4, buf, COLOR_WHITE, c, 2);
}

//draw frequency and note
static char note[5];

static void draw_pitch_fields(int hz_int){
    char buf[24];

    tft_fill_rect(0, FOOTER_Y, 320, 18, COLOR_BLACK);

    if (hz_int > 0){
        snprintf(buf, sizeof(buf), "FREQ %4d HZ", hz_int);
    }
    else{
        snprintf(buf, sizeof(buf), "FREQ  --- HZ");
    }

    tft_draw_text(8, FOOTER_Y, buf,
                  COLOR_WHITE, COLOR_BLACK, 2);

    snprintf(buf, sizeof(buf), "NOTE %-4s", note);

    tft_draw_text(176, FOOTER_Y, buf,
                  COLOR_WHITE, COLOR_BLACK, 2);
}

void ui_update(void){
    if (save_popup ||
        delete_popup ||
        s_mode == MODE_LIBRARY ||
        s_mode == MODE_SONGS ||
        s_mode == MODE_KEY) return;

    if (s_status_dirty){
        draw_status_bar();
        s_status_dirty = false;
    }

    int hz_int = (s_hz >= 1.0f) ?
                 (int)lroundf(s_hz) : 0;



    if (hz_int > 0){
        if (!app_key_note_label(s_hz, note))
            pitch_note_name(s_hz, note, sizeof(note));
    }
    else{
        snprintf(note, sizeof(note), "---");
    }

    //update only if values changed
    if (hz_int != s_drawn_hz ||
        strcmp(note, s_drawn_note) != 0){

        draw_pitch_fields(hz_int);

        s_drawn_hz = hz_int;
        strcpy(s_drawn_note, note);
    }
}

//draw main screen controls
static void draw_controls(void){
    uint16_t save_bg = (s_mode != MODE_IDLE || wave_saved) ?
                       RGB565(45, 60, 70) : RGB565(20, 100, 180);
    uint16_t lib_bg = RGB565(90, 50, 140);
    uint16_t key_bg = (s_mode == MODE_DRAW) ?
                      RGB565(52, 61, 55) : RGB565(54, 109, 79);
    tft_fill_rect(8, 184, 96, 34, save_bg);
    tft_fill_rect(112, 184, 96, 34, lib_bg);
    tft_fill_rect(216, 184, 96, 34, key_bg);
    tft_draw_text(wave_saved ? 23 : 31, 193, wave_saved ? "SAVED" : "SAVE",
                  (wave_saved || s_mode != MODE_IDLE) ? COLOR_GRAY : COLOR_WHITE,
                  save_bg, 2);
    tft_draw_text(118, 193, "LIBRARY", COLOR_WHITE, lib_bg, 2);
    tft_draw_text(243, 193, "KEY", s_mode == MODE_DRAW ? COLOR_GRAY : COLOR_WHITE,
                  key_bg, 2);
    tft_fill_rect(0, 222, 320, 18, COLOR_BLACK);
    tft_draw_text(8, 223, ui_sd_status, COLOR_WHITE, COLOR_BLACK, 2);
}

void ui_set_sd_status(void){
    ui_sd_status[23] = 0;

    if (!save_popup &&
        !delete_popup &&
        s_mode != MODE_LIBRARY &&
        s_mode != MODE_SONGS &&
        s_mode != MODE_SONG){

        draw_controls();
    }
}

void ui_set_library(int count){
    if (count < 0) count = 0;
    if (count > 100) count = 100;
    library_count = count;
}

//draw saved waveform library
static void draw_library(void){
    tft_fill_screen(COLOR_BLACK);

    tft_draw_text(8, 8, "WAVEFORMS",
                  COLOR_WHITE, COLOR_BLACK, 2);

    tft_fill_rect(220, 2, 92, 30, RGB565(90,50,140));

    tft_draw_text(236, 9, "SONGS",
                  COLOR_WHITE, RGB565(90,50,140), 2);

    if (!library_count){
        tft_draw_text(12, 50, "NO SAVED WAVES",
                      COLOR_WHITE, COLOR_BLACK, 2);
    }

    for (int row = 0; row < 4; row++){
        int i = page * 4 + row;

        if (i >= library_count) break;

        uint16_t color = i == selected ?
                         RGB565(20,100,180) : COLOR_GRAY;

        char label[24];

        if (ui_library[i] == 0){
            snprintf(label, sizeof(label), "WAVE.BIN");
        }
        else{
            snprintf(label, sizeof(label),
                     "WAVE%04d.BIN", ui_library[i]);
        }

        tft_fill_rect(8, 42 + row * 35,
                      304, 30, color);

        tft_draw_text(16, 49 + row * 35,
                      label, COLOR_WHITE, color, 2);

        

        //draw waveform preview
        if (app_preview(ui_library[i])){

            int mid = 57 + row * 35;
            int prev = mid -
                       (int)ui_preview_samples[0] * 12 / 32768;

            for (int k = 1; k < 64; k++){
                int y = mid -
                    (int)ui_preview_samples[k * 255 / 63] * 12 / 32768;

                tft_draw_line(
                    235 + k - 1, prev,
                    235 + k, y,
                    COLOR_GREEN
                );

                prev = y;
            }
        }
    }

    tft_fill_rect(5,190,73,32,COLOR_GRAY);
    tft_fill_rect(84,190,73,32,COL_PLAY);
    tft_fill_rect(163,190,73,32,RGB565(150,0,0));
    tft_fill_rect(242,190,73,32,COLOR_GRAY);

    tft_draw_text(17,198,"BACK",
                  COLOR_WHITE,COLOR_GRAY,2);

    tft_draw_text(96,198,"LOAD",
                  COLOR_WHITE,COL_PLAY,2);

    tft_draw_text(164,198,"DELETE",
                  COLOR_WHITE,RGB565(150,0,0),2);

    tft_draw_text(254,198,"NEXT",
                  COLOR_WHITE,COLOR_GRAY,2);

    tft_draw_text(8,224,ui_sd_status,
                  COLOR_WHITE,COLOR_BLACK,1);
}

//TFT key selection screen, 320 x 240, touch only.
//The same interface works for C major, D minor, F#/Gb major, etc.
static void draw_key_menu(void){
    uint16_t bg = RGB565(26, 36, 31);
    uint16_t tile = RGB565(51, 69, 58);
    uint16_t selected_color = RGB565(180, 95, 62);
    char label[16];
    app_key_label(label);
    tft_fill_screen(bg);
    tft_draw_text(16, 10, "CHOOSE KEY", COLOR_WHITE, bg, 2);
    tft_draw_text(285, 10, "X", COLOR_WHITE, bg, 2);

    tft_fill_rect(8, 42, 64, 54, tile);
    tft_fill_rect(248, 42, 64, 54, tile);
    tft_draw_text(32, 58, "<", COLOR_WHITE, tile, 3);
    tft_draw_text(273, 58, ">", COLOR_WHITE, tile, 3);
    tft_draw_text(82, 58, label, RGB565(248, 192, 141), bg, 2);

    tft_fill_rect(8, 110, 148, 40,
                  app_key_is_minor() ? tile : selected_color);
    tft_fill_rect(164, 110, 148, 40,
                  app_key_is_minor() ? selected_color : tile);
    tft_draw_text(43, 121, "MAJOR", COLOR_WHITE,
                  app_key_is_minor() ? tile : selected_color, 2);
    tft_draw_text(200, 121, "MINOR", COLOR_WHITE,
                  app_key_is_minor() ? selected_color : tile, 2);

    tft_fill_rect(8, 158, 148, 40,
                  app_key_uses_flats() ? tile : selected_color);
    tft_fill_rect(164, 158, 148, 40,
                  app_key_uses_flats() ? selected_color : tile);
    tft_draw_text(43, 169, "SHARP", COLOR_WHITE,
                  app_key_uses_flats() ? tile : selected_color, 2);
    tft_draw_text(211, 169, "FLAT", COLOR_WHITE,
                  app_key_uses_flats() ? selected_color : tile, 2);

    tft_fill_rect(76, 207, 168, 30, RGB565(76, 116, 88));
    tft_draw_text(135, 213, "DONE", COLOR_WHITE, RGB565(76, 116, 88), 2);
}

static void leave_key_menu(void){
    s_mode = key_return_mode;
    tft_fill_screen(COLOR_BLACK);
    s_drawn_hz = -2;
    s_status_dirty = true;
    ui_show_waveform();
    draw_controls();
    ui_update();
}

//return to home screen
static void home(void){
    s_mode = MODE_IDLE;

    tft_fill_screen(COLOR_BLACK);

    s_drawn_hz = -2;
    s_status_dirty = true;

    ui_show_waveform();
    draw_controls();
    ui_update();
}

void ui_set_wave_saved(bool saved){
    wave_saved = saved;

    if (!save_popup &&
        !delete_popup &&
        s_mode != MODE_LIBRARY &&
        s_mode != MODE_SONGS &&
        s_mode != MODE_SONG){

        draw_controls();
    }
}

//save confirmation popup
void ui_show_save_confirmation(void){
    wave_saved = true;
    draw_controls();
    save_popup = true;

    uint16_t bg = RGB565(32,32,32);

    tft_fill_rect(30,59,260,116,bg);
    tft_draw_rect(30,59,260,116,COLOR_GREEN);

    tft_draw_text(70,72,"SAVE SUCCESSFUL",
                  COLOR_GREEN,bg,2);

    tft_draw_text(88,98,ui_filename,
                  COLOR_WHITE,bg,2);

    tft_fill_rect(110,129,100,32,COL_PLAY);

    tft_draw_text(148,137,"OK",
                  COLOR_WHITE,COL_PLAY,2);
}

//delete confirmation popup
static void draw_delete_popup(void){
    delete_popup = true;

    uint16_t bg = RGB565(32,32,32);
    char label[24];

    if (ui_library[selected] == 0){
        snprintf(label,sizeof(label),"WAVE.BIN");
    }
    else{
        snprintf(label,sizeof(label),
                 "WAVE%04d.BIN",ui_library[selected]);
    }

    tft_fill_rect(30,59,260,116,bg);
    tft_draw_rect(30,59,260,116,COLOR_WHITE);

    tft_draw_text(70,72,"DELETE FILE?",
                  COLOR_WHITE,bg,2);

    tft_draw_text(88,98,label,
                  COLOR_WHITE,bg,2);

    tft_fill_rect(40,129,110,32,COLOR_GRAY);
    tft_fill_rect(170,129,110,32,RGB565(150,0,0));

    tft_draw_text(59,137,"CANCEL",
                  COLOR_WHITE,COLOR_GRAY,2);

    tft_draw_text(189,137,"DELETE",
                  COLOR_WHITE,RGB565(150,0,0),2);
}

//song selection screen
static void draw_songs(void){
    tft_fill_screen(COLOR_BLACK);

    tft_draw_text(8,8,"SONGS",
                  COLOR_WHITE,COLOR_BLACK,2);

    tft_fill_rect(8,42,304,40,RGB565(20,100,180));

    tft_draw_text(20,54,"ODE TO JOY",
                  COLOR_WHITE,RGB565(20,100,180),2);

    tft_fill_rect(8,92,304,40,RGB565(20,100,180));

    tft_draw_text(20,104,"JINGLE BELLS",
                  COLOR_WHITE,RGB565(20,100,180),2);

    tft_fill_rect(8,190,304,34,COLOR_GRAY);

    tft_draw_text(136,199,"BACK",
                  COLOR_WHITE,COLOR_GRAY,2);
}

//song playback screen
static void song_screen(void){
    tft_fill_screen(COLOR_BLACK);

    s_status_dirty = true;
    s_drawn_hz = -2;

    ui_show_waveform();

    tft_fill_rect(8,184,148,34,COL_DRAW);
    tft_fill_rect(164,184,148,34,COLOR_GRAY);

    tft_draw_text(58,193,"STOP",
                  COLOR_WHITE,COL_DRAW,2);

    tft_draw_text(196,193,"RESTART",
                  COLOR_WHITE,COLOR_GRAY,2);

    if (current_song == 0){
        tft_draw_text(8,223,"ODE TO JOY",
                      COLOR_WHITE,COLOR_BLACK,2);
    }
    else{
        tft_draw_text(8,223,"JINGLE BELLS",
                      COLOR_WHITE,COLOR_BLACK,2);
    }

    ui_update();
}

void ui_song_finished(void){
    set_mode(MODE_SONGS);
    draw_songs();
}