#include "pico/stdlib.h"
#include "audio/audio.h"
#include "i2c/i2c_bus.h"
#include "i2c/vl53l0x.h"
#include "i2c/pitch.h"
#include "i2c/touch.h"
#include "pins.h"
#include "tft.h"
#include "buttons.h"
#include "controls.h"
#include "rgb_led.h"
#include "ui.h"
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "ff.h"
#include "hardware/spi.h"

#define MIN_DISTANCE 0.0f
#define MAX_DISTANCE 250.0f
#define MIN_VOLUME 0.12f
#define MAX_VOLUME 1.0f
#define VOLUME_ALPHA 0.20f
#define RELEASE_ALPHA 0.14f
#define PITCH_ALPHA 0.40f
#define NOTE_HYSTERESIS 0.055f
#define SENSOR_TIMEOUT_MS 120
#define WAVE_SMOOTH_PASSES 4
#define TEMPO_MIN 0.65f
#define TEMPO_MAX 1.8f
#define TEMPO_SPEED_MAX 500.0f //mm/s
#define TEMPO_DEADBAND 20.0f //mm/s
#define TEMPO_ALPHA 0.22f

//store the active waveform
static int16_t g_wave[AUDIO_TABLE_LEN];
static bool playing = false;

//The ToF plays eight degrees of the key selected on the TFT.
//Default is C major. Changes affect audio notes, not GPIO or I2C settings.
static float notes[8] = {
    261.63f, 293.66f, 329.63f, 349.23f,
    392.00f, 440.00f, 493.88f, 523.25f
};
static char names[8][5] = {
    "C4", "D4", "E4", "F4", "G4", "A4", "B4", "C5"
};
static int key_root = 0;       // 0=C, 1=C#/Db, ... 11=B
static bool key_minor = false; // false=major, true=natural minor
static bool key_flats = false; // display enharmonic names using flats
static const char *sharp_names[12] = {
    "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
};
static const char *flat_names[12] = {
    "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"
};

static void rebuild_key(void){
    static const int major[8] = {0, 2, 4, 5, 7, 9, 11, 12};
    static const int minor[8] = {0, 2, 3, 5, 7, 8, 10, 12};
    const int *steps = key_minor ? minor : major;
    const char **spelling = key_flats ? flat_names : sharp_names;
    for (int i = 0; i < 8; i++){
        int semitone = key_root + steps[i];
        int pitch_class = semitone % 12;
        int octave = 4 + semitone / 12;
        notes[i] = 261.625565f * powf(2.0f, semitone / 12.0f);
        snprintf(names[i], sizeof(names[i]), "%s%d", spelling[pitch_class], octave);
    }
}

void app_key_step(int delta){
    key_root = (key_root + delta + 12) % 12;
    rebuild_key();
}

void app_key_mode(int minor){
    key_minor = minor != 0;
    rebuild_key();
}

void app_key_spelling(int flats){
    key_flats = flats != 0;
    rebuild_key();
}

int app_key_is_minor(void){ return key_minor; }
int app_key_uses_flats(void){ return key_flats; }
void app_key_label(char out[16]){
    const char *root = (key_flats ? flat_names : sharp_names)[key_root];
    snprintf(out, 16, "%s %s", root, key_minor ? "MINOR" : "MAJOR");
}

//Use selected key's actual note names, including flats.
//If gliding between notes, fall back to the existing pitch-name logic.
int app_key_note_label(float hz, char out[5]){
    if (hz <= 0.0f) return 0;
    int best = -1;
    float best_error = 1e10f;
    for (int i = 0; i < 8; i++){
        float error = fabsf(log2f(hz / notes[i]) * 12.0f);
        if (error < best_error){
            best_error = error;
            best = i;
        }
    }
    if (best >= 0 && best_error <= 0.45f){
        snprintf(out, 5, "%s", names[best]);
        return 1;
    }
    return 0;
}

// Require a few consistent, in-range readings before accepting hand distance.
// This rejects isolated readings; it cannot distinguish a hand from a
// stationary object inside the same distance range.
#define HAND_CONFIRM_SAMPLES 2
#define HAND_STABILITY_MM 100

static int hand_confirm = 0;
static uint16_t previous_raw_distance = 0;

static bool hand_distance_accepted(uint16_t distance){
    if (distance == TOF_INVALID_DISTANCE ||
        (float)distance < MIN_DISTANCE ||
        (float)distance > MAX_DISTANCE){
        hand_confirm = 0;
        previous_raw_distance = 0;
        return false;
    }

    if (hand_confirm > 0){
        int change = (int)distance - (int)previous_raw_distance;
        if (change < 0) change = -change;
        if (change > HAND_STABILITY_MM) hand_confirm = 0;
    }
    previous_raw_distance = distance;
    if (hand_confirm < HAND_CONFIRM_SAMPLES) hand_confirm++;
    return hand_confirm >= HAND_CONFIRM_SAMPLES;
}

//generate default sine waveform
static void make_sine(void){
    for (int i = 0; i < AUDIO_TABLE_LEN; i++){
        g_wave[i] = (int16_t)(32767.0f * sinf(6.2831853f * i / AUDIO_TABLE_LEN));
    }
}

//sD card uses the same SPI bus as the TFT
static FATFS sd_fs[1];
static bool sd_ready = false;

//deselect SD and restore display SPI settings
static void restore_tft_spi(void){
    gpio_put(SD_PIN_CS, 1);
    spi_set_format(TFT_SPI_INST, 8, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);
    spi_set_baudrate(TFT_SPI_INST, TFT_SPI_BAUD);
}

//mount SD card
static void init_sd(void){
    gpio_put(TFT_PIN_CS, 1);
    FRESULT result = f_mount(sd_fs, "0:", 1);
    sd_ready = (result == FR_OK);
    printf("SD mount: %d\n", (int)result);
    restore_tft_spi();
}

//save to a new file without overwriting older drawings
void app_save(void){
    if (!sd_ready){
        snprintf(ui_sd_status, sizeof(ui_sd_status), "%s", "SD NOT READY");
        ui_set_sd_status();
        return;
    }
    snprintf(ui_sd_status, sizeof(ui_sd_status), "%s", "SAVING");
    ui_set_sd_status();
    gpio_put(TFT_PIN_CS, 1);
    FIL file[1];
    UINT written[1] = {0};
    char path[24];
    bool ok = false;
    //find the first unused filename
    for (int i = 1; i <= 9999; i++){
        snprintf(path, sizeof(path), "0:/WAVE%04d.BIN", i);
        FRESULT result = f_open(file, path, FA_WRITE | FA_CREATE_NEW);
        if (result == FR_EXIST) continue;
        if (result != FR_OK) break;
        result = f_write(file, g_wave, sizeof(g_wave), written);
        FRESULT closed = f_close(file);
        //check that the entire waveform was written
        ok = result == FR_OK && closed == FR_OK && written[0] == sizeof(g_wave);
        if (!ok) f_unlink(path);
        break;
    }
    restore_tft_spi();
    snprintf(ui_sd_status, sizeof(ui_sd_status), "%s", ok ? "SAVED" : "SAVE ERROR");
    ui_set_sd_status();
    if (ok){
        printf("Saved: %s\n", path);
        //remove the drive prefix from the displayed filename
        for (int i = 0; i < 21; i++){
            ui_filename[i] = path[i + 3];
            if (ui_filename[i] == '\0') break;
        }
        ui_filename[21] = '\0';
        ui_show_save_confirmation();
    }
}

//find saved waveforms, including the original WAVE.BIN
void app_scan(void){
    int count = 0;
    DIR dir[1];
    FILINFO info[1];
    FRESULT result = FR_NOT_READY;
    if (sd_ready){
        gpio_put(TFT_PIN_CS, 1);
        result = f_opendir(dir, "0:/");
        if (result == FR_OK){
            while (count < 100){
                result = f_readdir(dir, info);
                if (result != FR_OK || !info[0].fname[0]) break;
                //skip directories and files with the wrong size
                if ((info[0].fattrib & AM_DIR) || info[0].fsize != sizeof(g_wave)) continue;
                if (!strcmp(info[0].fname, "WAVE.BIN")) ui_library[count++] = 0;
                else if (strlen(info[0].fname) == 12 && !strncmp(info[0].fname, "WAVE", 4) && !strcmp(info[0].fname + 8, ".BIN")){
                    int number = 0;
                    bool valid = true;
                    //extract the waveform number from the filename
                    for (int j = 4; j < 8; j++){
                        char c = info[0].fname[j];
                        if (c < '0' || c > '9') valid = false;
                        number = number * 10 + c - '0';
                    }
                    if (valid && number > 0) ui_library[count++] = number;
                }
            }
            f_closedir(dir);
        }
        restore_tft_spi();
    }
    //sort saved waveform numbers
    for (int i = 1; i < count; i++){
        int n = ui_library[i], j = i;
        while (j > 0 && ui_library[j-1] > n){ ui_library[j] = ui_library[j-1]; j--; }
        ui_library[j] = n;
    }
    ui_set_library(count);
    snprintf(ui_sd_status, sizeof(ui_sd_status), "%s", result == FR_OK ? "SD READY" : "SD READ ERROR");
    ui_set_sd_status();
}

//read a preview without changing the active audio waveform
bool app_preview(int number){
    if (!sd_ready) return false;
    char path[24];
    if (number == 0) snprintf(path, sizeof(path), "0:/WAVE.BIN");
    else snprintf(path, sizeof(path), "0:/WAVE%04d.BIN", number);
    FIL file[1];
    UINT received[1] = {0};
    gpio_put(TFT_PIN_CS, 1);
    FRESULT result = f_open(file, path, FA_READ);
    bool ok = false;
    if (result == FR_OK){
        result = f_read(file, ui_preview_samples, AUDIO_TABLE_LEN * sizeof(int16_t), received);
        FRESULT closed = f_close(file);
        ok = result == FR_OK && closed == FR_OK && received[0] == AUDIO_TABLE_LEN * sizeof(int16_t);
    }
    restore_tft_spi();
    return ok;
}

//delete selected waveform from SD card
bool app_remove(int number){
    if (!sd_ready) return false;
    char path[24];
    if (number == 0) snprintf(path, sizeof(path), "0:/WAVE.BIN");
    else snprintf(path, sizeof(path), "0:/WAVE%04d.BIN", number);
    gpio_put(TFT_PIN_CS, 1);
    FRESULT result = f_unlink(path);
    restore_tft_spi();
    if (result == FR_OK) app_scan();
    snprintf(ui_sd_status, sizeof(ui_sd_status), "%s", result == FR_OK ? "DELETED" : "DELETE ERROR");
    ui_set_sd_status();
    return result == FR_OK;
}

// Classify a hand-drawn waveform using one complete cycle.
// The waveform's playback samples are not changed by this function.
static void classify_waveform(const int16_t samples[], int first, int count){
    const int N = 96;
    const float PI2 = 6.283185307f;
    float y[96], centered[96], ref[96];
    float minimum = 32768.0f, maximum = -32768.0f;
    float mean = 0.0f, energy = 0.0f;

    if (count < 2 || first < 0 || first + count > AUDIO_TABLE_LEN) return;

    // Keep the exact range the visitor drew, not the padded waveform.
    for (int i = 0; i < N; i++){
        float pos = (float)i * (count - 1) / (N - 1);
        int k = (int)pos;
        int next = (k + 1 < count) ? k + 1 : k;
        float v = samples[first + k] +
                  (pos - k) * (samples[first + next] - samples[first + k]);
        y[i] = v;
        mean += v;
        if (v < minimum) minimum = v;
        if (v > maximum) maximum = v;
    }
    float range = maximum - minimum;
    mean /= N;
    for (int i = 0; i < N; i++){
        centered[i] = y[i] - mean;
        energy += centered[i] * centered[i];
    }

    const char *result = "CUSTOM";
    if (range < 2500.0f || energy / N < 650.0f * 650.0f){
        result = "FLAT";
    } else {
        int flat_steps = 0, jumps = 0;
        float jump_threshold = 0.24f * range;
        float flat_threshold = 0.012f * range;
        float biggest_jump = 0.0f;

        // Do not include last->first here: an ordinary diagonal must not
        // appear to have a sawtooth reset at the wraparound boundary.
        for (int i = 1; i < N; i++){
            float diff = fabsf(y[i] - y[i - 1]);
            if (diff < flat_threshold) flat_steps++;
            if (diff > jump_threshold) jumps++;
            if (diff > biggest_jump) biggest_jump = diff;
        }
        float flat_fraction = (float)flat_steps / (N - 1);

        // A near-straight ramp is a LINE, not a periodic saw or triangle.
        // R^2 of a straight-line fit is robust to small finger jitter.
        float sum_xy = 0.0f, sum_xx = 0.0f;
        for (int i = 0; i < N; i++){
            float x = (float)i - 0.5f * (N - 1);
            sum_xy += x * centered[i];
            sum_xx += x * x;
        }
        float line_quality = (sum_xy * sum_xy) / (sum_xx * energy);
        if (jumps == 0 && line_quality > 0.92f){
            result = "LINE";
        } else {
            // Fit one roughly complete cycle. Accept a little stretching
            // because real finger-drawn waves are rarely exactly periodic.
            const float cycles[] = {0.85f, 0.925f, 1.0f, 1.075f, 1.15f, 2.0f};
            float scores[4] = {1.0f, 1.0f, 1.0f, 1.0f};
            for (int c = 0; c < 6; c++){
                for (int phase = 0; phase < 48; phase++){
                    // 0: sine, 1: square, 2: triangle, 3: sawtooth
                    for (int type = 0; type < 4; type++){
                        // Multi-cycle square and saw templates tend to fit
                        // random scribbles; reserve them for one cycle.
                        if (c == 5 && type >= 1) continue;
                        float ref_mean = 0.0f;
                        for (int i = 0; i < N; i++){
                            float t = cycles[c] * (float)i / (N - 1) +
                                      (float)phase / 48.0f;
                            t -= floorf(t);
                            if (type == 0) ref[i] = sinf(PI2 * t);
                            else if (type == 1) ref[i] = t < 0.5f ? 1.0f : -1.0f;
                            else if (type == 2) ref[i] = 1.0f - 4.0f * fabsf(t - 0.5f);
                            else ref[i] = 2.0f * t - 1.0f;
                            ref_mean += ref[i];
                        }
                        ref_mean /= N;
                        float cross = 0.0f, ref_energy = 0.0f;
                        for (int i = 0; i < N; i++){
                            float r = ref[i] - ref_mean;
                            cross += centered[i] * r;
                            ref_energy += r * r;
                        }
                        if (ref_energy < 0.0001f) continue;
                        float error = 1.0f - cross * cross / (energy * ref_energy);
                        if (error < 0.0f) error = 0.0f;
                        if (error < scores[type]) scores[type] = error;
                    }
                }
            }

            // Square needs sustained plateaus; saw needs a visible reset.
            // Rounded waves are allowed a generous sine/triangle tie margin.
            if (jumps >= 1 && scores[3] < 0.40f &&
                scores[3] + 0.07f < scores[1] &&
                flat_fraction < 0.75f){
                result = "SAW";
            } else if (jumps >= 1 && flat_fraction >= 0.60f &&
                       scores[1] < 0.40f){
                result = "SQUARE";
            } else if (scores[0] <= 0.42f && scores[0] <= scores[2] + 0.007f){
                result = "SINE";
            } else if (scores[2] <= 0.28f){
                result = "TRIANG";
            } else if (scores[0] <= 0.42f){
                result = "SINE";
            }
            printf("Fit errors: sine=%.3f square=%.3f triangle=%.3f saw=%.3f\n",
                   scores[0], scores[1], scores[2], scores[3]);
            printf("Shape: line_fit=%.3f flat=%.2f jumps=%d max_jump=%.2f\n",
                   line_quality, flat_fraction, jumps, biggest_jump / range);
        }
    }
    snprintf(ui_wave_name, sizeof(ui_wave_name), "%s", result);
    ui_set_waveform_name();
    printf("Closest waveform: %s\n", result);
}

//load a saved waveform into the audio driver
bool app_load(int number){
    if (!sd_ready) return false;
    char path[24];
    if (number == 0) snprintf(path, sizeof(path), "0:/WAVE.BIN");
    else snprintf(path, sizeof(path), "0:/WAVE%04d.BIN", number);
    FIL file[1];
    UINT received[1] = {0};
    int16_t samples[AUDIO_TABLE_LEN];
    gpio_put(TFT_PIN_CS, 1);
    FRESULT result = f_open(file, path, FA_READ);
    bool ok = false;
    if (result == FR_OK){
        result = f_read(file, samples, sizeof(samples), received);
        FRESULT closed = f_close(file);
        ok = result == FR_OK && closed == FR_OK && received[0] == sizeof(samples);
    }
    restore_tft_spi();
    if (!ok || !audio_set_wavetable(samples, AUDIO_TABLE_LEN, 2)){
        snprintf(ui_sd_status, sizeof(ui_sd_status), "%s", "LOAD ERROR");
        ui_set_sd_status();
        return false;
    }
    for (int i = 0; i < AUDIO_TABLE_LEN; i++) g_wave[i] = samples[i];
    classify_waveform(g_wave, 0, AUDIO_TABLE_LEN);
    for (int i = 0; i < 256; i++){
        ui_wave[i] = g_wave[i];
    }
    ui_show_waveform();
    snprintf(ui_sd_status, sizeof(ui_sd_status), "%s", "LOADED");
    ui_set_sd_status();
    ui_set_wave_saved(true);
    return true;
}

//convert touch coordinates into waveform samples
void app_submit_drawing(void){
    //get the number of points from the UI
    uint16_t n = ui_point_count;
    if (n < 2){
        return;
    }

    bool filled[AUDIO_TABLE_LEN] = {false};
    int16_t wave[AUDIO_TABLE_LEN] = {0};

    //map x to sample index and y to amplitude
    for (int i = 0; i < n; i++){
        int x = ui_point_x[i];
        int y = ui_point_y[i];

        if (x < 0 || x >= CANVAS_W || y < 0 || y >= CANVAS_H){
            continue;
        }

        float amplitude = 1.0f - 2.0f * y / (CANVAS_H - 1);
        wave[x] = (int16_t)(32767.0f * amplitude);
        filled[x] = true;
    }

    //find first drawn sample
    int first = -1;
    for (int i = 0; i < AUDIO_TABLE_LEN; i++){
        if (filled[i]){
            first = i;
            break;
        }
    }

    if (first == -1){
        return;
    }

    //fill samples before first point
    for (int i = 0; i < first; i++){
        wave[i] = wave[first];
    }

    //interpolate between drawn points
    int left = first;
    for (int right = first + 1; right < AUDIO_TABLE_LEN; right++){
        if (!filled[right]){
            continue;
        }

        for (int i = left + 1; i < right; i++){
            float fraction = (float)(i - left) / (right - left);
            wave[i] = (int16_t)(wave[left] + fraction * (wave[right] - wave[left]));
        }
        left = right;
    }

    //fill samples after last point
    for (int i = left + 1; i < AUDIO_TABLE_LEN; i++){
        wave[i] = wave[left];
    }

    int16_t raw[AUDIO_TABLE_LEN];
    for (int i = 0; i < AUDIO_TABLE_LEN; i++) raw[i] = wave[i];

    //smooth the waveform including the wraparound between periods
    int16_t temp[AUDIO_TABLE_LEN];
    for (int pass = 0; pass < WAVE_SMOOTH_PASSES; pass++){
        for (int i = 0; i < AUDIO_TABLE_LEN; i++){
            int prev = (i + AUDIO_TABLE_LEN - 1) % AUDIO_TABLE_LEN;
            int next = (i + 1) % AUDIO_TABLE_LEN;
            temp[i] = (int16_t)(((int32_t)wave[prev] + 2 * (int32_t)wave[i] + wave[next]) / 4);
        }
        for (int i = 0; i < AUDIO_TABLE_LEN; i++){
            wave[i] = temp[i];
        }
    }

    //find and remove DC offset
    float mean = 0.0f;
    for (int i = 0; i < AUDIO_TABLE_LEN; i++){
        mean += wave[i];
    }
    mean /= AUDIO_TABLE_LEN;

    for (int i = 0; i < AUDIO_TABLE_LEN; i++){
        float sample = wave[i] - mean;
        if (sample > 32767.0f){
            sample = 32767.0f;
        }
        if (sample < -32768.0f){
            sample = -32768.0f;
        }
        wave[i] = (int16_t)sample;
    }

    //load and display custom waveform
    if (audio_set_wavetable(wave, AUDIO_TABLE_LEN, 2)){
        for (int i = 0; i < AUDIO_TABLE_LEN; i++){
            g_wave[i] = wave[i];
        }
        for (int i = 0; i < 256; i++){
            ui_wave[i] = g_wave[i];
        }
        ui_show_waveform();
        classify_waveform(raw, first, left - first + 1);
        ui_set_wave_saved(false);
        snprintf(ui_sd_status, sizeof(ui_sd_status), "%s", sd_ready ? "SD READY" : "SD NOT READY");
        ui_set_sd_status();
        printf("Custom waveform loaded\n");
        printf("Submitted %u points\n", (unsigned)n);
    } else {
        printf("Waveform loading failed\n");
    }
}

//built-in ode to joy melody
static const uint8_t song_notes[] = {
    2,2,3,4,4,3,2,1,0,0,1,2,2,1,1,
    2,2,3,4,4,3,2,1,0,0,1,2,1,0,0
};
static const uint8_t jingle_notes[] = {
    2,2,2, 2,2,2, 2,4,0,1,2,
    3,3,3,3,3,2,2,2,2,1,1,2,1,4,
    2,2,2, 2,2,2, 2,4,0,1,2,
    3,3,3,3,3,2,2,2,4,4,3,1,0
};
static const uint16_t jingle_durations[] = {
    200,200,400, 200,200,400, 200,200,200,200,800,
    200,200,200,200,200,200,200,100,100,200,200,200,400,400,
    200,200,400, 200,200,400, 200,200,200,200,800,
    200,200,200,200,200,200,200,100,100,200,200,200,800
};
static int selected_song = 0;
void app_song_select(int number){
    selected_song = number == 1 ? 1 : 0;
}
static bool song_playing = false;
static bool song_gap = false;
static int16_t string_wave[AUDIO_TABLE_LEN];
static bool string_loaded = false;
static float song_hz = 0.0f;
static float song_envelope = 0.0f;
static float song_note_ms = 0.0f;
static float vibrato_phase = 0.0f;

static absolute_time_t vibrato_tick;

//free-play vibrato (Person 4). Uses the same vibrato_phase as the song vibrato.
//the rate comes from knob 2 (1-10 Hz). While a song plays, update_song() owns the phase.
static void update_vibrato(void){
    absolute_time_t now = get_absolute_time();
    float dt = absolute_time_diff_us(vibrato_tick, now) / 1000000.0f;
    vibrato_tick = now;
    if (song_playing) return;
    vibrato_phase += 6.2831853f * controls_vibrato_rate_hz() * dt;
    vibrato_phase = fmodf(vibrato_phase, 6.2831853f);
}

//f(t) = f0 * (1 + d * sin(2*pi*fv*t))
static float vibrato_apply(float f0, float depth){
    return f0 * (1.0f + depth * sinf(vibrato_phase));
}

//soft bowed-string tone, with progressively weaker harmonics
static void make_strings(void){
    for (int i = 0; i < AUDIO_TABLE_LEN; i++){
        float x = 6.2831853f * i / AUDIO_TABLE_LEN;
        float v = 0.58f * sinf(x) + 0.20f * sinf(2*x)
                + 0.10f * sinf(3*x) + 0.055f * sinf(4*x)
                + 0.035f * sinf(5*x) + 0.015f * sinf(6*x);
        string_wave[i] = (int16_t)(30000.0f * v);
    }
}
static int song_index = 0;
static absolute_time_t song_tick;
static float song_remaining_ms = 0.0f;
static float song_tempo = TEMPO_MIN;
static float hand_speed = 0.0f;
static float previous_distance = 0.0f;
static bool speed_ready = false;
static absolute_time_t speed_time;

//estimate speed from consecutive valid distance readings
static void update_hand_speed(float distance){
    absolute_time_t now = get_absolute_time();
    if (speed_ready){
        float dt = absolute_time_diff_us(speed_time, now) / 1000000.0f;
        if (dt > 0.0f && dt <= 0.25f){
            float speed = fabsf(distance - previous_distance) / dt;
            if (speed > TEMPO_SPEED_MAX) speed = TEMPO_SPEED_MAX;
            hand_speed += 0.28f * (speed - hand_speed);
        } else {
            hand_speed = 0.0f;
        }
    }
    previous_distance = distance;
    speed_time = now;
    speed_ready = true;
}

//start song playback with the string waveform
void app_song_start(void){
    playing = false;
    audio_set_volume(0.0f);
    audio_play();
    if (!string_loaded){
        make_strings();
        string_loaded = audio_set_wavetable(string_wave, AUDIO_TABLE_LEN, 1);
    }
    //reset song playback state
    song_envelope = 0.0f;
    song_note_ms = 0.0f;
    vibrato_phase = 0.0f;
    song_hz = 0.0f;
    song_playing = true;
    song_gap = false;
    song_index = 0;
    song_tick = get_absolute_time();
    song_remaining_ms = 0.0f;
    song_tempo = TEMPO_MIN;
    hand_speed = 0.0f;
    speed_ready = false;
    audio_set_volume(0.0f);
    audio_play();
}

void app_song_stop(void){
    song_playing = false;
    audio_set_volume(0.0f);
    if (string_loaded){
        //restore the user's waveform while the audio timer is still running.
        if (audio_set_wavetable(g_wave, AUDIO_TABLE_LEN, 1)){
            string_loaded = false;
        } else {
            printf("Waveform restore failed\n");
        }
    }
    audio_stop();
    ui_set_pitch(0.0f);
}

static void update_song(void){
    if (!song_playing) return;
    absolute_time_t now = get_absolute_time();
    //convert elapsed time from us to ms
    float elapsed = absolute_time_diff_us(song_tick, now) / 1000.0f;
    song_tick = now;
    //advance musical time at the current tempo
    song_remaining_ms -= elapsed * song_tempo;
    song_note_ms += elapsed;
    //advance the 5 Hz vibrato phase
    vibrato_phase += 6.2831853f * 5.0f * elapsed / 1000.0f;
    vibrato_phase = fmodf(vibrato_phase, 6.2831853f);
    if (song_remaining_ms > 0.0f) return;
    //insert a short gap between notes
    if (song_gap){
        song_gap = false;
        song_remaining_ms += 25.0f;
        return;
    }
    int song_count = selected_song == 1 ? sizeof(jingle_notes) : sizeof(song_notes);
    if (song_index >= song_count){
        app_song_stop();
        ui_song_finished();
        return;
    }
    //set note duration in ms
    int duration = 400;
    if (song_index == 12 || song_index == 27) duration = 600;
    if (song_index == 13 || song_index == 28) duration = 200;
    if (song_index == 14 || song_index == 29) duration = 800;
    if (selected_song == 1) duration = jingle_durations[song_index];
    //get the next note from the selected song
    int note = selected_song == 1 ? jingle_notes[song_index] : song_notes[song_index];
    song_index++;
    float hz = notes[note];
    song_hz = hz;
    song_note_ms = 0.0f;
    song_envelope *= 0.65f;
    audio_set_frequency(hz);
    ui_set_pitch(hz);
    song_gap = true;
    song_remaining_ms += duration - 25;
}

//start playback
void app_play_start(void){
    playing = true;
    audio_play();
    if (string_loaded && audio_set_wavetable(g_wave, AUDIO_TABLE_LEN, 1))
        string_loaded = false;
    ui_set_pitch(audio_get_frequency());
    printf("Playback started\n");
}

//stop playback
void app_play_stop(void){
    playing = false;
    //let the main loop fade out before stopping audio
    ui_set_pitch(0.0f);
    printf("Playback stopped\n");
}

int main(void){
    stdio_init_all();
    sleep_ms(3000);
    printf("DRAW-A-MIN STARTED\n");

    //initialize ToF sensor
    init_i2c();
    int result = init_tof();
    bool tof_ok = (result == 0);
    if (tof_ok){
        printf("ToF initialized successfully\n");
    } else {
        printf("ToF initialization failed: %d\n", result);
    }

    //initialize audio
    audio_init(15);
    audio_set_volume(0.0f);
    make_sine();
    if (!audio_set_wavetable(g_wave, AUDIO_TABLE_LEN, 1)){
        printf("Sine waveform loading failed\n");
    }
    audio_set_frequency(440.0f);

    //initialize buttons and display
    buttons_init();
    controls_init();
    rgb_led_init();
    vibrato_tick = get_absolute_time();
    tft_init();
    tft_set_rotation(3);
    tft_fill_screen(COLOR_BLACK);
    init_sd();

    //initialize touchscreen
    int touch_result = init_touch();
    bool touch_ok = (touch_result == 0);
    rgb_led_set_error(!tof_ok || !touch_ok);
    if (touch_ok){
        printf("Touch: READY\n");
    } else {
        printf("Touch initialization failed: %d\n", touch_result);
    }

    //initialize UI and display sine waveform
    ui_init();
    snprintf(ui_sd_status, sizeof(ui_sd_status), "%s", sd_ready ? "SD READY" : "SD NOT READY");
    ui_set_sd_status();
    for (int i = 0; i < 256; i++){
        ui_wave[i] = g_wave[i];
    }
    ui_show_waveform();
    snprintf(ui_wave_name, sizeof(ui_wave_name), "%s", "SINE");
    ui_set_waveform_name();
    ui_set_pitch(0.0f);
    ui_update();

    //initialize timers
    absolute_time_t next_sensor = get_absolute_time();
    absolute_time_t next_touch = get_absolute_time();
    absolute_time_t next_ui = get_absolute_time();
    float smooth_volume = 0.0f;
    float target_volume = 0.0f;
    float smooth_pitch = 440.0f;
    float target_pitch = 440.0f;
    int note_index = -1;
    bool have_distance = false;
    absolute_time_t last_valid = get_absolute_time();
    absolute_time_t next_audio = get_absolute_time();
    absolute_time_t next_log = get_absolute_time();
    const int count = sizeof(notes) / sizeof(notes[0]);

    // Gesture Hero: a short PLAY press operates normally; hold to toggle slow mode.
    // The website is read-only and receives this setting through serial printf.
    bool hero_play_pending = false;
    bool hero_slow = false;
    uint32_t hero_press_ms = 0;

    while (true){

        controls_update();
        update_vibrato();
        rgb_led_update(ui_mode());
        //check button presses
        uint8_t button_events = buttons_poll();
        if (button_events & BTN_MASK(BTN_PLAY)){
            // Defer PLAY until release so a long hold doesn't start/stop audio.
            hero_play_pending = true;
            hero_press_ms = to_ms_since_boot(get_absolute_time());
            button_events &= (uint8_t)~BTN_MASK(BTN_PLAY);
        }
        if (button_events != 0){
            ui_handle_buttons(button_events);
            printf("UI mode: %d\n", ui_mode());
        }
        if (hero_play_pending && gpio_get(BTN_PIN_PLAY)){
            uint32_t held_ms = to_ms_since_boot(get_absolute_time()) - hero_press_ms;
            if (held_ms >= 650){
                hero_slow = !hero_slow;
                printf("GAME_SPEED,%s\n", hero_slow ? "SLOW" : "NORMAL");
            } else {
                ui_handle_buttons(BTN_MASK(BTN_PLAY));
                printf("UI mode: %d\n", ui_mode());
            }
            hero_play_pending = false;
        }

        //read touchscreen every 5 ms
        if (time_reached(next_touch)){
            if (touch_ok){
                int status = read_touch();
                if (status == 1){
                    rotate_touch(3);
                    int x = touch_get_x();
                    int y = touch_get_y();
                    ui_touch(true, x, y);
                } else {
                    ui_touch(false, 0, 0);
                }
            }
            next_touch = make_timeout_time_ms(5);
        }

        update_song();

        //read distance every 20 ms
        if (time_reached(next_sensor)){
            if (tof_ok && (playing || song_playing)){
                uint16_t distance = read_distance();
                if (hand_distance_accepted(distance)){
                    float d = filter_distance(distance);
                    if (song_playing) update_hand_speed(d);
                    //limit distance to the playable range
                    if (d < MIN_DISTANCE){
                        d = MIN_DISTANCE;
                    }
                    if (d > MAX_DISTANCE){
                        d = MAX_DISTANCE;
                    }

                    //map distance to a position between 0 and 1
                    float position = (MAX_DISTANCE - d) / (MAX_DISTANCE - MIN_DISTANCE);
                    if (!song_playing){
                        //select the initial note based on hand position
                        if (note_index < 0){
                            note_index = (int)(position * count);
                            if (note_index >= count){
                                note_index = count - 1;
                            }
                            smooth_pitch = notes[note_index];
                        }

                        //prevent note switching near a boundary
                        while (note_index < count - 1 &&
                               position > (float)(note_index + 1) / count + NOTE_HYSTERESIS){
                            note_index++;
                        }
                        while (note_index > 0 &&
                               position < (float)note_index / count - NOTE_HYSTERESIS){
                            note_index--;
                        }

                        target_pitch = notes[note_index];
                    }
                    //increase volume as the hand moves closer
                    target_volume = MIN_VOLUME + position * (MAX_VOLUME - MIN_VOLUME);
                    last_valid = get_absolute_time();
                    have_distance = true;

                    //limit serial output to avoid slowing the main loop
                    if (time_reached(next_log)){
                        printf("Distance: %u mm; Note: %s; Pitch: %.2f Hz; Volume: %.2f%%\n",
                               (unsigned)distance, song_playing ? "SONG" : names[note_index], audio_get_frequency(), smooth_volume * 100.0f);
                        if (song_playing){
                            printf("Hand speed: %.1f mm/s; Tempo: %.2fx (%.0f BPM)\n",
                                   hand_speed, song_tempo, 150.0f * song_tempo);
                        }
                        next_log = make_timeout_time_ms(200);
                    }
                }
            }
            next_sensor = make_timeout_time_ms(20);
        }

        //smooth audio independently of new sensor readings
        if (time_reached(next_audio)){
            //mute audio if playback stops or sensor data expires
            if ((!playing && !song_playing) || !tof_ok || !have_distance ||
                absolute_time_diff_us(last_valid, get_absolute_time()) >= SENSOR_TIMEOUT_MS * 1000){
                target_volume = 0.0f;
                have_distance = false;
            }

            if (!playing){
                note_index = -1;
            }

            //map hand speed to tempo independently of volume
            if (song_playing){
                if (!have_distance){
                    speed_ready = false;
                    hand_speed = 0.0f;
                }
                //ignore small movements and normalize hand speed
                float motion = (hand_speed - TEMPO_DEADBAND) /
                               (TEMPO_SPEED_MAX - TEMPO_DEADBAND);
                if (motion < 0.0f) motion = 0.0f;
                if (motion > 1.0f) motion = 1.0f;
                float target_tempo = TEMPO_MIN + motion * (TEMPO_MAX - TEMPO_MIN);
                song_tempo += TEMPO_ALPHA * (target_tempo - song_tempo);
            }

            //glide between notes
            smooth_pitch += PITCH_ALPHA * (target_pitch - smooth_pitch);

            //fade in and out gradually
            float alpha = VOLUME_ALPHA;
            if (target_volume < smooth_volume){
                alpha = RELEASE_ALPHA;
            }
            smooth_volume += alpha * (target_volume - smooth_volume);
            if (target_volume == 0.0f && smooth_volume < 0.0001f){
                smooth_volume = 0.0f;
            }

            if (song_playing){
                //bow-like attack and release, with delayed vibrato.
                float envelope_target = song_gap ? 1.0f : 0.0f;
                if (song_gap && song_remaining_ms < 55.0f)
                    envelope_target = fmaxf(0.0f, song_remaining_ms / 55.0f);
                song_envelope += (song_gap ? 0.22f : 0.30f) *
                                 (envelope_target - song_envelope);
                //gradually increase vibrato depth
                float depth = fminf(song_note_ms / 180.0f, 1.0f) * 0.004f;
                if (song_hz > 0.0f)
                    audio_set_frequency(song_hz * (1.0f + depth * sinf(vibrato_phase)));
                audio_set_volume(0.85f * smooth_volume * song_envelope * controls_volume());   
            } else {
                audio_set_frequency(vibrato_apply(smooth_pitch, controls_vibrato_depth()));
                audio_set_volume(smooth_volume * controls_volume());
            }
            if (playing && have_distance && !audio_is_playing()){
                audio_play();
            }
            //stop audio once the fade out is complete
            if (!playing && !song_playing && smooth_volume == 0.0f && audio_is_playing()){
                audio_stop();
            }

            if (playing){
                ui_set_pitch(audio_get_frequency());
            } else if (!song_playing){
                ui_set_pitch(0.0f);
            }
            next_audio = make_timeout_time_ms(10);
        }

        //update display every 25 ms
        if (time_reached(next_ui)){
            ui_update();
            next_ui = make_timeout_time_ms(25);
        }
        tight_loop_contents();
    }
}