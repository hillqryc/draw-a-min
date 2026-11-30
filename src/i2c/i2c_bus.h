#ifndef I2C_BUS_H
#define I2C_BUS)H

#include "hardware/i2c.h"

#define I2C_SDA 4
#define I2C_SCL 5
#define I2C_PORT i2c0
#define I2C_BAUD 100000
#define I2C_TIMEOUT 5000

void init_i2c(void);

#endif