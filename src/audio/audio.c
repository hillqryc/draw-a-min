#include "pico/stdlib.h"
#include "audio.h"
#include "hardware/pwm.h"

#define SYS_CLK_HZ 150000000.0f
#define WRAP 9999

static uint audio_slice;

void audio_init(uint gpio) {
    gpio_set_function(gpio, GPIO_FUNC_PWM);

    audio_slice = pwm_gpio_to_slice_num(gpio);

    // f_pwm = f_clk / [clkdiv * (wrap + 1)]
    pwm_set_wrap(audio_slice, WRAP);
    pwm_set_gpio_level(gpio, (WRAP + 1) / 800);
    audio_set_frequency(440.0f);
    pwm_set_enabled(audio_slice, true);
}

void audio_set_frequency(float hz) {
    // clkdiv = f_clk / [f_target * (wrap + 1)]
    float clkdiv = SYS_CLK_HZ / (hz * (WRAP + 1));
    if (clkdiv < 1.0f)   clkdiv = 1.0f;
    if (clkdiv > 256.0f) clkdiv = 256.0f;
    pwm_set_clkdiv(audio_slice, clkdiv);
}