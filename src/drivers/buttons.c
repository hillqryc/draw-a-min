#include "buttons.h"
#include "pins.h"
#include "pico/stdlib.h"

#define DEBOUNCE_MS 20   // input must be stable this long before it counts

static const uint8_t k_pins[BTN_COUNT] = {BTN_PIN_REC, BTN_PIN_PLAY, BTN_PIN_CLEAR};

static bool     s_stable[BTN_COUNT];   // debounced state, true = pressed
static uint8_t  s_count[BTN_COUNT];    // consecutive samples that disagree with s_stable
static uint32_t s_last_ms;

void buttons_init(void) {
    for (int i = 0; i < BTN_COUNT; i++) {
        gpio_init(k_pins[i]);
        gpio_set_dir(k_pins[i], GPIO_IN);
        gpio_pull_up(k_pins[i]);       // active-low switches
        s_stable[i] = false;
        s_count[i] = 0;
    }
    s_last_ms = to_ms_since_boot(get_absolute_time());
}

uint8_t buttons_poll(void) {
    uint8_t events = 0;
    uint32_t now = to_ms_since_boot(get_absolute_time());

    while ((int32_t)(now - s_last_ms) >= 1) {   // one sample per elapsed millisecond
        s_last_ms++;
        for (int i = 0; i < BTN_COUNT; i++) {
            bool raw = !gpio_get(k_pins[i]);    // low = pressed
            if (raw == s_stable[i]) {
                s_count[i] = 0;
            } else if (++s_count[i] >= DEBOUNCE_MS) {
                s_stable[i] = raw;
                s_count[i] = 0;
                if (raw) events |= BTN_MASK(i); // press edge only
            }
        }
    }
    return events;
}
