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

    //enable internal pull-up resistors
    gpio_pull_up(I2C_SDA);
    gpio_pull_up(I2C_SCL);
}


int tof_write(uint8_t reg, uint8_t data) {
    uint8_t buffer[2] = {reg, data};

    //write both bytes, generate STOP
    //2: successful, -1: communication error, -2: timeout
    return i2c_write_timeout_us(
        I2C_PORT, TOF_ADDR, buffer, 2, false, I2C_TIMEOUT
    ); 
}

int tof_read(uint8_t reg){
    //send reg address w/o STOP
    int result = i2c_write_timeout_us(
        I2C_PORT, TOF_ADDR, &reg, 1, true, I2C_TIMEOUT
    );

    //return err if reg address not transmitted
    if (result != 1){
        return result;
    }

    //generate repeated START, read data, generate STOP
    return i2c_read_timeout_us(
        I2C_PORT, TOF_ADDR, data, len, false, I2C_TIMEOUT
    );
}

int init_tof(){
    
}

uint16_t read_distance(){

}

//////////////////////////////////////////////////////////////////////////////

/*int main() {
    stdio_init_all();
}*/