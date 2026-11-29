#include "pico/stdlib.h"
#include "audio.h"
#include "hardware/pwm.h"

void audio_init(uint gpio) {
    gpio_set_function(gpio, GPIO_FUNC_PWM);

    uint slice = pwm_gpio_to_slice_num(gpio);

    // f_pwm = f_clk / [clkdiv * (wrap + 1)]
    pwm_set_clkdiv(slice, 34.09f);
    pwm_set_wrap(slice, 9999);
    pwm_set_gpio_level(gpio, 5000);
    pwm_set_enabled(slice, true);
}