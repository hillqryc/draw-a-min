#include <stdio.h>
#include <stdlib.h>
#include "pico/stdlib.h"
#include <math.h>
#include <string.h>
#include "hardware/i2c.h"

//////////////////////////////////////////////////////////////////////////////

#define I2C_SDA 2
#define I2C_SCL 3
#define I2C_PORT i2c0
#define I2C_BAUD 100000
#define I2C_TIMEOUT 5000

//////////////////////////////////////////////////////////////////////////////

void init_i2c() {
    i2c_init(I2C_PORT, I2C_BAUD);

    gpio_set_function(I2C_SDA, GPIO_FUNC_I2C);
    gpio_set_function(I2C_SCL, GPIO_FUNC_I2C);

    //enable internal pull-up resistors
    gpio_pull_up(I2C_SDA);
    gpio_pull_up(I2C_SCL);
}


