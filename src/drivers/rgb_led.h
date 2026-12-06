#ifndef RGB_LED_H
#define RGB_LED_H

#include <stdbool.h>

//configure the three LED pins (LED starts off)
void rgb_led_init(void);

//true = blink red regardless of mode (hardware or system error)
void rgb_led_set_error(bool error);

//show the colour for the current UI mode; call every main loop iteration (non-blocking)
//IDLE = blue, DRAW = green, PLAY = red, ERROR = blinking red
void rgb_led_update(int ui_mode);

#endif

