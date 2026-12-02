#ifndef VL53L0X_H
#define VL53L0X_H

#include <stdint.h>

#define TOF_INVALID_DISTANCE UINT16_MAX

int tof_write(uint8_t reg, uint8_t data);
int tof_read(uint8_t reg, uint8_t data[], uint8_t len);
int init_tof(void);
uint16_t read_distance(void);

#endif