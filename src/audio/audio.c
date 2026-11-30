#pragma GCC optimize("O2") // for fast compilation

#include "pico/stdlib.h"
#include "audio.h"
#include "hardware/pwm.h"
#include <math.h>
#include <string.h>

#define SAMPLE_RATE 20000
#define WRAP 1023
#define MID 512 // silence
#define MAX_SWING 511
#define GLIDE_SHIFT 8
#define MAX_FREQ 5000.0f

static uint audio_gpio;
static volatile bool playing = false;
static volatile uint32_t target_inc = 0;
static uint32_t cur_inc = 0;
static uint32_t phase = 0;
static int32_t  gain  = 0; 
static repeating_timer_t timer;
static volatile int32_t volume = 128;
static int16_t tables[2][AUDIO_TABLE_LEN];
static volatile int active  = 0;
static volatile int pending = -1;
static volatile uint8_t active_id  = 0;
static volatile uint8_t pending_id = 0;
static volatile uint32_t max_tick_us = 0; // for measuring speed of tick

// function in RAM for faster accesses
static bool __not_in_flash_func(audio_tick)(repeating_timer_t *rt) {
    uint32_t start = time_us_32(); // comment this out later
    
    if (pending >= 0) {
        active = pending;
        active_id = pending_id;
        pending = -1;
    }

    int32_t diff = (int32_t)(target_inc - cur_inc);
    cur_inc += diff >> GLIDE_SHIFT;
    phase += cur_inc;
    
    int32_t target = playing ? volume : 0;
    if (gain < target) gain++; // fade up
    if (gain > target) gain--; // fade dowm

    int32_t sample = tables[active][phase >> 24];
    uint16_t level = MID + ((sample * gain) >> 15);

    pwm_set_gpio_level(audio_gpio, level);

    uint32_t took = time_us_32() - start;
    if (took > max_tick_us) max_tick_us = took;
    return true; 
}

void audio_init(uint gpio) {
    for (int i = 0; i < AUDIO_TABLE_LEN; i++) {
        float angle = 2.0f * 3.14159265f * i / AUDIO_TABLE_LEN;
        tables[0][i] = (int16_t)(32767.0f * sinf(angle));
    }

    audio_gpio = gpio;
    gpio_set_function(gpio, GPIO_FUNC_PWM);
    uint slice = pwm_gpio_to_slice_num(gpio);

    // f_pwm = f_clk / [clkdiv * (wrap + 1)]
    pwm_set_clkdiv(slice, 1.0f);
    pwm_set_wrap(slice, WRAP);
    pwm_set_gpio_level(gpio, MID);
    pwm_set_enabled(slice, true);

    audio_set_frequency(440.0f);
    cur_inc = target_inc;
    add_repeating_timer_us(-1000000 / SAMPLE_RATE, audio_tick, NULL, &timer);
}

// pitch
void audio_set_frequency(float hz) {
    // clkdiv = f_clk / [f_target * (wrap + 1)]
    if (hz < 0.0f) hz = 0.0f;
    if (hz > MAX_FREQ) hz = MAX_FREQ;
    target_inc = (uint32_t)(hz * (4294967296.0f / SAMPLE_RATE));
}

void audio_set_volume(float v) {
    if (v < 0.0f) v = 0.0f;
    if (v > 1.0f) v = 1.0f;
    volume = (int32_t)(v * MAX_SWING);
}

bool audio_set_wavetable(const int16_t *samples, int count, uint8_t id) {
    if (samples == NULL || count != AUDIO_TABLE_LEN) return false;

    while (pending >= 0) { }
    int spare = 1 - active;
    memcpy(tables[spare], samples, sizeof(tables[spare]));
    pending_id = id;
    pending = spare;
    return true;
}

float audio_get_volume(void) {
    return (float)volume / MAX_SWING;
}

float audio_get_frequency(void) {
    // hz = target_inc * SAMPLE_RATE / 2^32
    return (float)target_inc / (4294967296.0f / SAMPLE_RATE);
}
void audio_play(void) {
    playing = true;
}

void audio_stop(void) {
    playing = false;
}

bool audio_is_playing(void) {
    return playing;
}

uint8_t audio_get_wavetable_id(void) {
    return active_id;
}

// for measuring tick speed 
uint32_t audio_get_max_tick_us(void) { 
    return max_tick_us; 
}

void audio_reset_max_tick_us(void) { 
    max_tick_us = 0; 
}