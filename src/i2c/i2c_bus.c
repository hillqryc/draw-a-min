#include <stdio.h>
#include <stdlib.h>
#include "pico/stdlib.h"
#include <math.h>
#include <string.h>
#include "hardware/i2c.h"

//////////////////////////////////////////////////////////////////////////////

#define I2C_SDA 4
#define I2C_SCL 5
#define I2C_PORT i2c0
#define I2C_BAUD 100000
#define I2C_TIMEOUT 5000

#define TOF_ADDR 0x29

//VL53L0X registers
#define TOF_RANGE_START 0x00
#define TOF_INTERRUPT_CLEAR 0x0B
#define TOF_INTERRUPT_STATUS 0x13
#define TOF_RANGE_STATUS 0x14
#define TOF_DISTANCE_REG 0x1E
#define TOF_MODEL_IDENTIFY 0xC0


//////////////////////////////////////////////////////////////////////////////

void init_i2c() {
    i2c_init(I2C_PORT, I2C_BAUD);

    gpio_set_function(I2C_SDA, GPIO_FUNC_I2C);
    gpio_set_function(I2C_SCL, GPIO_FUNC_I2C);

    gpio_pull_up(I2C_SDA);
    gpio_pull_up(I2C_SCL);
}


int tof_write(uint8_t reg, uint8_t data) {
    
}

int tof_read(uint8_t reg){

}

void init_tof(){

}

uint16_t read_distance(){

}

//////////////////////////////////////////////////////////////////////////////

/*int main() {
    stdio_init_all();
}*/