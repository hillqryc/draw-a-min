#include "pitch.h"

//distance limits (mm)
#define MIN_DISTANCE 100.0f
#define MAX_DISTANCE 500.0f

//frequency limits (Hz)
#define MIN_PITCH 220.0f
#define MAX_PITCH 880.0f 

//distance smoothing coefficient
#define FILTER_ALPHA 0.25f

float distance_to_pitch(float distance){
    //keep distance to usable range
    if (distance < MIN_DISTANCE){
        distance = MIN_DISTANCE;
    }

    if (distance > MAX_DISTANCE){
        distance = MAX_DISTANCE;
    }

    return MAX_PITCH - (distance - MIN_DISTANCE) * (MAX_PITCH - MIN_PITCH) / (MAX_DISTANCE - MIN_DISTANCE);
}

float filter_distance(uint16_t distance){
    static float filtered = 0.0f;
    static int initialized = 0;

    //initialize filter w/ first measurement
    if (initialized == 0){
        filtered = distance;
        initialized = 1;
    }
    else{ 
        //exponential smoothing 
        filtered = FILTER_ALPHA * distance + (1.0f - FILTER_ALPHA) * filtered; 
    }

    return filtered;
}