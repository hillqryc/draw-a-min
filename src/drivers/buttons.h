#pragma once
#include <stdint.h>

typedef enum {
    BTN_REC = 0,
    BTN_PLAY,
    BTN_CLEAR,
    BTN_COUNT
} button_id_t;

#define BTN_MASK(id) (1u << (id))

void buttons_init(void);

// Call as often as you like from the main loop. Internally it samples every
// 1 ms and returns a bitmask of buttons that had a debounced press event
// since the last call (one event per physical press).
uint8_t buttons_poll(void);
