#include "controls.h"
#include "pins.h"
#include "pico/stdlib.h"
#include "hardware/adc.h"

//first ADC input pin (GPIO40 on the RP2350B, GPIO26 on the RP2350A)
#ifndef ADC_BASE_PIN
#define ADC_BASE_PIN 40
#endif

#define ADC_MAX 4095.0f          //12-bit converter
#define CONTROL_PERIOD_MS 10     //100 Hz sampling
#define CONTROL_ALPHA 0.15f      //smoothing: y = a*u + (1-a)*y
#define END_MARGIN 0.01f         //ignore the last 1% at each end so 0 and 1 are reachable

static const uint8_t k_pins[KNOB_COUNT] = {
    KNOB_PIN_VIB_DEPTH, KNOB_PIN_VIB_RATE, KNOB_PIN_VOLUME
};

//used when the knobs are disabled or before the first reading
static const float k_default[KNOB_COUNT] = {
    0.0f,                                                              //no vibrato
    (5.0f - VIBRATO_RATE_MIN_HZ) / (VIBRATO_RATE_MAX_HZ - VIBRATO_RATE_MIN_HZ), //5 Hz
    1.0f                                                               //full volume
};

static float s_filtered[KNOB_COUNT];   //y_k for each knob
static bool s_seeded = false;
static absolute_time_t s_next;

void controls_init(void){
#if KNOBS_ENABLED
    adc_init();
    for (int i = 0; i < KNOB_COUNT; i++){
        adc_gpio_init(k_pins[i]);
    }
#endif
    s_seeded = false;
    s_next = get_absolute_time();
}

void controls_update(void){
#if KNOBS_ENABLED
    if (!time_reached(s_next)) return;
    s_next = make_timeout_time_ms(CONTROL_PERIOD_MS);

    for (int i = 0; i < KNOB_COUNT; i++){
        adc_select_input(k_pins[i] - ADC_BASE_PIN);
        float u = adc_read() / ADC_MAX;                 //u_k = A_k / A_max
        if (!s_seeded){
            s_filtered[i] = u;                          //start at the real position
        } else {
            s_filtered[i] = CONTROL_ALPHA * u + (1.0f - CONTROL_ALPHA) * s_filtered[i];
        }
    }
    s_seeded = true;
#endif
}

float controls_get(int knob){
    if (knob < 0 || knob >= KNOB_COUNT) return 0.0f;
    if (!KNOBS_ENABLED || !s_seeded) return k_default[knob];

    float v = (s_filtered[knob] - END_MARGIN) / (1.0f - 2.0f * END_MARGIN);
    if (v < 0.0f) v = 0.0f;
    if (v > 1.0f) v = 1.0f;
    return v;
}

float controls_vibrato_depth(void){
    return VIBRATO_DEPTH_MAX * controls_get(KNOB_VIB_DEPTH);
}

float controls_vibrato_rate_hz(void){
    return VIBRATO_RATE_MIN_HZ +
           (VIBRATO_RATE_MAX_HZ - VIBRATO_RATE_MIN_HZ) * controls_get(KNOB_VIB_RATE);
}

//master volume gain. The square gives an audio taper, so the knob feels even to the ear.
//with the knobs disabled this is 1.0, so the sound is unchanged.
float controls_volume(void){
    float v = controls_get(KNOB_VOLUME);
    return v * v;
}

