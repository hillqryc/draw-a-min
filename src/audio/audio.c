#include "pico/stdlib.h"
#include "audio.h"
#include "hardware/pwm.h"
#include <math.h>

#define SAMPLE_RATE 20000
#define WRAP 1023
#define MID 512 // silence
#define TABLE_LEN 256
#define MAX_SWING 511

static uint audio_gpio;
static volatile bool playing = false;
static volatile uint32_t phase_inc = 0;
static uint32_t phase = 0;
static int32_t  gain  = 0; 
static repeating_timer_t timer;
static int16_t wave_table[TABLE_LEN];
static volatile int32_t volume = 128;

static bool audio_tick(repeating_timer_t *rt) {
    phase += phase_inc; // one full trip around is one cycle of wave
    
    int32_t target = playing ? volume : 0;
    if (gain < target) gain++; // fade up
    if (gain > target) gain--; // fade dowm

    int32_t sample = wave_table[phase >> 24];
    uint16_t level = MID + ((sample * gain) >> 15);

    pwm_set_gpio_level(audio_gpio, level);
    return true; 
}

void audio_init(uint gpio) {
    for (int i = 0; i < TABLE_LEN; i++) {
        float angle = 2.0f * 3.14159265f * i / TABLE_LEN;
        wave_table[i] = (int16_t)(32767.0f * sinf(angle));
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
    add_repeating_timer_us(-1000000 / SAMPLE_RATE, audio_tick, NULL, &timer);
}

// pitch
void audio_set_frequency(float hz) {
    // clkdiv = f_clk / [f_target * (wrap + 1)]
    phase_inc = (uint32_t)(hz * (4294967296.0f / SAMPLE_RATE));
}

void audio_set_volume(float v) {
    if (v < 0.0f) v = 0.0f;
    if (v > 1.0f) v = 1.0f;
    volume = (int32_t)(v * MAX_SWING);
}

float audio_get_volume(void) {
    return (float)volume / MAX_SWING;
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