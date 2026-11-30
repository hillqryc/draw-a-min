#ifndef PITCH_H
#define PITCH_H 

#include <stdint.h>

float distance_to_pitch(float distance);
float filter_distance(uint16_t distance);

#endif