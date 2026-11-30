#ifndef AUDIO_H
#define AUDIO_H

#include "pico/types.h"

void audio_init(uint gpio);
void audio_set_frequency(float hz); 
void audio_play(void);
void audio_stop(void);
bool audio_is_playing(void);
void audio_set_volume(float volume); 
float audio_get_volume(void);

#endif 