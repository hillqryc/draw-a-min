#ifndef AUDIO_H
#define AUDIO_H

#include "pico/types.h"
#include <stdint.h>

#define AUDIO_TABLE_LEN 256

void audio_init(uint gpio);
void audio_set_frequency(float hz); 
void audio_play(void);
void audio_stop(void);
bool audio_is_playing(void);
void audio_set_volume(float volume); 
float audio_get_volume(void);
bool audio_set_wavetable(const int16_t *samples, int count, uint8_t id);
float audio_get_frequency(void);
uint8_t audio_get_wavetable_id(void);

uint32_t audio_get_max_tick_us(void);
void audio_reset_max_tick_us(void);

#endif 