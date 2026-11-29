#include "pico/stdlib.h"
#include "audio.h"
#include "hardware/pwm.h"

#define SAMPLE_RATE 20000
#define WRAP 1023
#define MID 512 // silence
#define AMP 128 // amplitude 

static uint audio_gpio;
static volatile bool playing = false;
static volatile uint32_t phase_inc = 0;
static uint32_t phase = 0;
static repeating_timer_t timer;

static bool audio_tick(repeating_timer_t *rt) {
    phase += phase_inc; // one full trip around is one cycle of wave
    uint16_t level;
    if (!playing) level = MID;
    else if (phase < 0x80000000u) level = MID + AMP;  
    else level = MID - AMP;

    pwm_set_gpio_level(audio_gpio, level);
    return true; 
}

void audio_init(uint gpio) {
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

void audio_play(void) {
    playing = true;
}

void audio_stop(void) {
    playing = false;
}

bool audio_is_playing(void) {
    return playing;
}