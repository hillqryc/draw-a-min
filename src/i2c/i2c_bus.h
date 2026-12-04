#ifndef I2C_BUS_H
#define I2C_BUS_H

#include "hardware/i2c.h"

//tof sensor
#define TOF_SDA 2
#define TOF_SCL 3
#define I2C_PORT i2c1

//touchscreen
#define TOUCH_SDA 4
#define TOUCH_SCL 5
#define TOUCH_I2C i2c0

#define I2C_BAUD 100000
#define I2C_TIMEOUT 5000

void init_i2c(void);

#endif