#ifndef CONTROLS_H
#define CONTROLS_H

#include <stdbool.h>

//knob indices
#define KNOB_COUNT      3
#define KNOB_VIB_DEPTH  0
#define KNOB_VIB_RATE   1
#define KNOB_VOLUME     2

//parameter ranges
#define VIBRATO_DEPTH_MAX   0.05f   //0 <= d <= 0.05
#define VIBRATO_RATE_MIN_HZ 1.0f    //1 <= fv <= 10 Hz
#define VIBRATO_RATE_MAX_HZ 10.0f

//initialize the ADC and the knob pins
void controls_init(void);

//sample and filter the knobs; call every main loop iteration (paced to 100 Hz inside)
void controls_update(void);

//filtered knob position, 0.0 to 1.0
float controls_get(int knob);

//audio parameters
float controls_vibrato_depth(void);     //d, 0 to 0.05
float controls_vibrato_rate_hz(void);   //fv, 1 to 10 Hz
float controls_volume(void);            //master volume gain, 0 to 1 (1 = full)

#endif


