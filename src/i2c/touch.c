#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "i2c_bus.h"
#include "touch.h"

#define TOUCH_ADDR 0x38

#define TOUCH_MODE 0x00
#define TOUCH_STATUS 0x02
#define TOUCH_X_HIGH 0x03
#define TOUCH_X_LOW 0x04
#define TOUCH_Y_HIGH 0x05
#define TOUCH_Y_LOW 0x06
#define TOUCH_THRESHOLD 0x80
#define TOUCH_CHIP_ID 0xA3
#define TOUCH_VENDOR_ID 0xA8

#define TOUCH_WIDTH 240
#define TOUCH_HEIGHT 320

static uint16_t touch_x = 0;
static uint16_t touch_y = 0;

//write to touch controller register
int touch_write(uint8_t reg, uint8_t data){
    uint8_t buf[2] = {reg, data};

    int result = i2c_write_timeout_us(
        TOUCH_I2C, TOUCH_ADDR, buf, 2, false, I2C_TIMEOUT
    );

    if (result != 2){
    printf("Touch register write failed: %d\n", result);
    return result < 0 ? result : -1;
}

    return 0;
}

//read from touch controller registers
int touch_read(uint8_t reg, uint8_t data[], uint8_t len){
    int result = i2c_write_timeout_us(
        TOUCH_I2C, TOUCH_ADDR, &reg, 1, true, I2C_TIMEOUT
    );

    if (result != 1){
        return -1;
    }

    return i2c_read_timeout_us(
        TOUCH_I2C, TOUCH_ADDR, data, len, false, I2C_TIMEOUT
    );
}

int init_touch(void){
    sleep_ms(100);

    uint8_t vendor_id = 0;
    uint8_t chip_id = 0;

    //read vendor ID
    int result = touch_read(TOUCH_VENDOR_ID, &vendor_id, 1);
    printf("Vendor read result: %d\n", result);

    if (result != 1){
        return -1;
    }

    printf("Touch vendor ID: 0x%02X\n", vendor_id);

    //read chip ID
    result = touch_read(TOUCH_CHIP_ID, &chip_id, 1);
    printf("Chip read result: %d\n", result);

    if (result != 1){
        return -2;
    }

    printf("Touch chip ID: 0x%02X\n", chip_id);

    //verify vendor ID
    if (vendor_id != 0x11){
        return -3;
    }

    //verify chip ID
    if (chip_id != 0x06 &&
        chip_id != 0x36 &&
        chip_id != 0x64){
        return -4;
    }

    //set touch threshold
    if (touch_write(TOUCH_THRESHOLD, 128) != 0){
        return -5;
    }

    return 0;
}

uint16_t touch_get_x(void){
    return touch_x;
}

uint16_t touch_get_y(void){
    return touch_y;
}

int read_touch(void){
    uint8_t data[5];

    //read touch status, coord registers
    int result = touch_read(TOUCH_STATUS, data, 5);

    //handle communication errors
    if (result != 5){
        if (result < 0){
            return result;
        }
        return -1;
    }

    uint8_t touches = data[0] & 0x0F; //get number of touch points

    //no touch detected
    if (touches == 0){
        return 0;
    }

    if (touches > 2){ //invalid touch count
        return -1;
    }

    //combine upper & lower coordinate bits
    uint16_t x = ((uint16_t)(data[1] & 0x0F) << 8) | data[2];
    uint16_t y = ((uint16_t)(data[3] & 0x0F) << 8) | data[4];

    //check coord bounds
    if (x >= TOUCH_WIDTH || y >= TOUCH_HEIGHT){
        return -1;
    }

    //store valid touch coordinates
    touch_x = x;
    touch_y = y;

    return 1;
}

int rotate_touch(uint8_t rotation){
    uint16_t raw_x = touch_x;
    uint16_t raw_y = touch_y;

    //rotate coords to match display orientation
    if (rotation == 0){ //default, no rotation
        return 0;
    }
    else if (rotation == 1){
        touch_x = TOUCH_HEIGHT - 1 - raw_y;
        touch_y = raw_x;
    }
    else if (rotation == 2){
        touch_x = TOUCH_WIDTH - 1 - raw_x;
        touch_y = TOUCH_HEIGHT - 1 - raw_y;
    }
    else if (rotation == 3){
        touch_x = raw_y;
        touch_y = TOUCH_WIDTH - 1 - raw_x;
    }
    else{
        return -1;
    }

    return 0;
}