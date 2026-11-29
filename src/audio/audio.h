#ifndef AUDIO_H
#define AUDIO_H

#include "pico/types.h"

void audio_init(uint gpio);
void audio_set_frequency(float hz); 

#endif 