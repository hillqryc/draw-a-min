#include "rgb_led.h"
#include "pins.h"
#include "ui.h"
#include "pico/stdlib.h"

#define ERROR_BLINK_MS 250   //toggles every 250 ms (2 Hz blink)

static bool s_error = false;

//turn one colour on or off, handling common-anode or common-cathode wiring
static void set_pin(uint pin, bool on){
    gpio_put(pin, RGB_ACTIVE_LOW ? !on : on);
}

static void show(bool r, bool g, bool b){
    set_pin(RGB_PIN_R, r);
    set_pin(RGB_PIN_G, g);
    set_pin(RGB_PIN_B, b);
}

void rgb_led_init(void){
    const uint pins[3] = {RGB_PIN_R, RGB_PIN_G, RGB_PIN_B};
    for (int i = 0; i < 3; i++){
        gpio_init(pins[i]);
        gpio_set_dir(pins[i], GPIO_OUT);
    }
    show(false, false, false);
}

void rgb_led_set_error(bool error){
    s_error = error;
}

void rgb_led_update(int mode){
    if (s_error){
        //blink from the system clock, no delays
        bool on = (to_ms_since_boot(get_absolute_time()) / ERROR_BLINK_MS) & 1;
        show(on, false, false);
        return;
    }
    switch (mode){
        case MODE_DRAW:
            show(false, true, false);   //green
            break;
        case MODE_PLAY:
        case MODE_SONG:
            show(true, false, false);   //red: audio is playing
            break;
        default:
            show(false, false, true);   //blue: idle (also library and song menus)
            break;
    }
}



