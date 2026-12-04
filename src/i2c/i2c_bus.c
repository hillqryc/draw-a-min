#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "i2c_bus.h"

void init_i2c(void){

    //initialize I2C1 for ToF sensor
    i2c_init(I2C_PORT, I2C_BAUD);

    gpio_set_function(TOF_SDA, GPIO_FUNC_I2C);
    gpio_set_function(TOF_SCL, GPIO_FUNC_I2C);

    gpio_pull_up(TOF_SDA);
    gpio_pull_up(TOF_SCL);

    //initialize I2C0 for touchscreen
    i2c_init(TOUCH_I2C, I2C_BAUD);

    gpio_set_function(TOUCH_SDA, GPIO_FUNC_I2C);
    gpio_set_function(TOUCH_SCL, GPIO_FUNC_I2C);

    gpio_pull_up(TOUCH_SDA);
    gpio_pull_up(TOUCH_SCL);
}