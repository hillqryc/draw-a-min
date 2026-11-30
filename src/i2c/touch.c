#include "pico/stdlib.h"
#include "i2c_bus.h"
#include "touch.h"

#define TOUCH_ADDR 0x38

#define TOUCH_MODE 0x00
#define TOUCH_STATUS 0x02
#define TOUCH_X_HIGH 0X03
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