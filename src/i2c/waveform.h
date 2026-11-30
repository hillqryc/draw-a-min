#ifndef WAVEFORM_H
#define WAVEFORM_H

#include <stdint.h>

void clear_waveform(void);

int add_waveform_point(uint16_t x, uint16_t y, uint16_t width, uint16_t height);

int generate_waveform(void);

int16_t waveform_get_sample(int index);

int send_waveform(uint8_t id);

#endif