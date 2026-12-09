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

#define MIN_DISTANCE 100.0f
#define MAX_DISTANCE 800.0f
#define MIN_VOLUME 0.005f
#define MAX_VOLUME 1.0f
#define VOLUME_ALPHA 0.20f
#define RELEASE_ALPHA 0.14f
#define PITCH_ALPHA 0.40f
#define NOTE_HYSTERESIS 0.025f
#define SENSOR_TIMEOUT_MS 250
#define WAVE_SMOOTH_PASSES 4
#define TEMPO_MIN 0.65f
#define TEMPO_MAX 1.8f
#define TEMPO_SPEED_MAX 500.0f //mm/s
#define TEMPO_DEADBAND 35.0f //mm/s
#define TEMPO_ALPHA 0.22f

//store the active waveform
static int16_t g_wave[AUDIO_TABLE_LEN];
static bool playing = false;

//send active waveform to website
static void print_waveform(void){
    printf("WAVE,");

    for (int i = 0; i < AUDIO_TABLE_LEN; i++){
        printf("%d", g_wave[i]);

        if (i < AUDIO_TABLE_LEN - 1){
            printf(",");
        }
    }

    printf("\n");
}

//c major scale
static const float notes[] = {
    261.63f, 293.66f, 329.63f, 349.23f,
    392.00f, 440.00f, 493.88f, 523.25f
};

static const char names[][3] = {
    "C4", "D4", "E4", "F4", "G4", "A4", "B4", "C5"
};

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
//mount SD card
static void init_sd(void){

    //deselect TFT
    gpio_put(TFT_PIN_CS, 1);

    //initialize SD chip select
    gpio_init(SD_PIN_CS);
    gpio_put(SD_PIN_CS, 1);
    gpio_set_dir(SD_PIN_CS, GPIO_OUT);

    sleep_ms(100);

    //mount SD card
    FRESULT result = f_mount(sd_fs, "0:", 1);
    sd_ready = (result == FR_OK);

    printf("SD mount: %d\n", (int)result);

    //restore display SPI settings
    restore_tft_spi();

    sleep_ms(100);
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
        print_waveform();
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

static void check_sda(void){
    printf("SDA: %d, SCL: %d\n",
           gpio_get(TOUCH_SDA),
           gpio_get(TOUCH_SCL));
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

//compare waveform points with normalized standard shapes
//compare the drawn shape over different periods and phases
static void classify_waveform(const int16_t samples[], int first, int count){
    const char names[][7] = {"SINE", "SQUARE", "TRIANG", "SAW"};
    const int N = 64;
    const int PHASES = 64;
    float y[N], ref[N];
    float mean = 0.0f, energy = 0.0f;
    if (count < 2) return;
    //resample only the actual drawn interval
    for (int i = 0; i < N; i++){
        float pos = (float)i * (count - 1) / (N - 1);
        int k = (int)pos;
        int next = k + 1 < count ? k + 1 : k;
        y[i] = samples[first + k] + (pos - k) * (samples[first + next] - samples[first + k]);
        mean += y[i];
    }
    //remove DC offset before comparing shapes
    mean /= N;
    for (int i = 0; i < N; i++){
        y[i] -= mean;
        energy += y[i] * y[i];
    }
    //check for a nearly flat waveform
    if (energy / N < 1000.0f * 1000.0f){
        snprintf(ui_wave_name, sizeof(ui_wave_name), "%s", "FLAT");
        ui_set_waveform_name();
        return;
    }
    float scores[4] = {2, 2, 2, 2};
    //fit partial cycles and multiple cycles, not just one period
    for (int step = 0; step <= 30; step++){
        float cycles = 0.5f + 0.125f * step;
        for (int phase = 0; phase < PHASES; phase++){
            for (int type = 0; type < 4; type++){
                float avg = 0.0f;
                for (int i = 0; i < N; i++){
                    float t = cycles * i / (N - 1) + (float)phase / PHASES;
                    t -= floorf(t);
                    if (type == 0) ref[i] = sinf(6.2831853f * t);
                    else if (type == 1) ref[i] = t < 0.5f ? 1.0f : -1.0f;
                    else if (type == 2) ref[i] = 1.0f - 4.0f * fabsf(t - 0.5f);
                    else ref[i] = 2.0f * t - 1.0f;
                    avg += ref[i];
                }
                avg /= N;
                float cross = 0.0f, power = 0.0f;
                for (int i = 0; i < N; i++){
                    float r = ref[i] - avg;
                    cross += y[i] * r;
                    power += r * r;
                }
                if (power < 0.0001f) continue;
                //calculate normalized fitting error
                float error = fmaxf(0.0f, 1.0f - cross * cross / (energy * power));
                if (error < scores[type]) scores[type] = error;
            }
        }
    }
    //select the shape with the lowest error
    int best = 0;
    for (int i = 0; i < 4; i++){
        printf("%s fit error: %.4f\n", names[i], scores[i]);
        if (scores[i] < scores[best]) best = i;
    }
    //prefer sine when the sine and triangle fits are nearly tied
    if (best == 2 && scores[0] <= scores[2] + 0.025f) best = 0;
    snprintf(ui_wave_name, sizeof(ui_wave_name), "%s", names[best]);
    ui_set_waveform_name();
    printf("Closest waveform: %s\n", names[best]);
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
    print_waveform();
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
        print_waveform();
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

    printf("After audio init\n");
    check_sda();

    //initialize buttons and display
    buttons_init();
    check_sda();
    controls_init();
    check_sda();
    rgb_led_init();
    check_sda();
    vibrato_tick = get_absolute_time();
    
    //deselect SD card before using SPI
gpio_init(SD_PIN_CS);
gpio_put(SD_PIN_CS, 1);
gpio_set_dir(SD_PIN_CS, GPIO_OUT);

//initialize TFT
tft_init();
check_sda();
//initialize SD card
init_sd();
check_sda();

//reinitialize TFT after SD communication
tft_init();
check_sda();
tft_set_rotation(1);
tft_fill_screen(COLOR_BLACK);


    //temporarily disable touch to test display
    bool touch_ok = false;
    rgb_led_set_error(!tof_ok || !touch_ok);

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

    while (true){

        controls_update();
        update_vibrato();
        rgb_led_update(ui_mode());
        //check button presses
        uint8_t button_events = buttons_poll();
        if (button_events != 0){
            ui_handle_buttons(button_events);
            printf("UI mode: %d\n", ui_mode());
        }

        //read touchscreen every 5 ms
        if (time_reached(next_touch)){
            if (touch_ok){
                int status = read_touch();
                if (status == 1){
                    rotate_touch(1);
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
                if (distance != TOF_INVALID_DISTANCE){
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
                        //send physical control values to website
                        printf("KNOBS,%.3f,%.3f,%.5f\n",
                            controls_volume(),
                            controls_vibrato_rate_hz(),
                            controls_vibrato_depth());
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
