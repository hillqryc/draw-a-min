#include "pico/stdlib.h"
#include "i2c_bus.h"
#include "vl53l0x.h"

#define TOF_ADDR 0x29

//VL53L0X registers
#define TOF_RANGE_START 0x00
#define TOF_SEQUENCE_CONFIG 0x01
#define TOF_INTERRUPT_CONFIG 0x0A
#define TOF_INTERRUPT_CLEAR 0x0B
#define TOF_INTERRUPT_STATUS 0x13
#define TOF_RANGE_STATUS 0x14
#define TOF_DISTANCE_REG 0x1E
#define TOF_MSRC_CONFIG 0x60
#define TOF_GPIO_MUX 0x84
#define TOF_IO_CONFIG 0x89
#define TOF_SPAD_ENABLE 0xB0
#define TOF_MODEL_IDENTIFY 0xC0

#define TOF_CAL_TIMEOUT 500

static uint8_t stop_variable = 0;

//VL53L0X initialization + tuning adapted from //https://github.com/pololu/vl53l0x-arduino
//Reference SPAD configuration adapted from the Pololu VL53L0X driver (kept sensor-specific reg seq)

//////////////////////////////////////////////////////////////////////////////

int tof_write(uint8_t reg, uint8_t data) {
    uint8_t buffer[2] = {reg, data};

    //write both bytes, generate STOP
    //2: successful, -1: communication error, -2: timeout
    return i2c_write_timeout_us(
        I2C_PORT, TOF_ADDR, buffer, 2, false, I2C_TIMEOUT
    ); 
}

int tof_read(uint8_t reg, uint8_t data[], uint8_t len){
    //send reg address w/o STOP
    int result = i2c_write_timeout_us(
        I2C_PORT, TOF_ADDR, &reg, 1, true, I2C_TIMEOUT
    );

    //check if reg address transmitted successfully
    if (result != 1){
        //keep original err code
        if (result < 0){
            return result;
        }
        return -1; //communication error for incomplete write
    }

    //generate repeated START, read data, generate STOP
    return i2c_read_timeout_us(
        I2C_PORT, TOF_ADDR, data, len, false, I2C_TIMEOUT
    );
}

//////////////////////////////////////////////////////////////////////////////

//read one register byte
static int read_reg(uint8_t reg){
    uint8_t data[1];

    int result = tof_read(reg, data, 1);

    if (result != 1){
        if (result < 0){
            return result;
        }
        return -1;
    }

    return data[0];
}

//write one register byte
static int write_reg(uint8_t reg, uint8_t data){

    int result = tof_write(reg, data);

    if (result != 2){
        if (result < 0){
            return result;
        }
        return -1;
    }

    return 0;
}

static int configure_spads(void){

    int value;

    //access SPAD config registers
    if (write_reg(0x80, 0x01) < 0 || write_reg(0xFF, 0x01) < 0 ||
        write_reg(0x00, 0x00) < 0 || write_reg(0xFF, 0x06) < 0){
        return -1;
    }

    value = read_reg(0x83);

    if (value < 0){
        return -1;
    }

    if (write_reg(0x83, value | 0x04) < 0 ||
        write_reg(0xFF, 0x07) < 0 ||
        write_reg(0x81, 0x01) < 0 ||
        write_reg(0x80, 0x01) < 0 ||
        write_reg(0x94, 0x6B) < 0 ||
        write_reg(0x83, 0x00) < 0){
        return -1;
    }

    //wait for SPAD info
    uint32_t start = time_us_32();

    while (1){
        value = read_reg(0x83);

        if (value < 0){
            return -1;
        }

        if (value != 0){
            break;
        }

        //check for timeout
        if (time_us_32() - start >= TOF_CAL_TIMEOUT * 1000u){
            return -2;
        }

        sleep_ms(1);
    }

    if (write_reg(0x83, 0x01) < 0){
        return -1;
    }

    value = read_reg(0x92);

    if (value < 0){
        return -1;
    }

    //extract SPAD count and type
    int spad_count = value & 0x7F;
    int spad_type = (value >> 7) & 0x01;

    //restore normal register configuration
    if (write_reg(0x81, 0x00) < 0 ||
        write_reg(0xFF, 0x06) < 0){
        return -1;
    }

    value = read_reg(0x83);

    if (value < 0){
        return -1;
    }

    if (write_reg(0x83, value & ~0x04) < 0 ||
        write_reg(0xFF, 0x01) < 0 ||
        write_reg(0x00, 0x01) < 0 ||
        write_reg(0xFF, 0x00) < 0 ||
        write_reg(0x80, 0x00) < 0){
        return -1;
    }

    //read factory SPAD enable map
    uint8_t spad_map[6];

    if (tof_read(TOF_SPAD_ENABLE, spad_map, 6) != 6){
        return -1;
    }

    if (write_reg(0xFF, 0x01) < 0 ||
        write_reg(0x4F, 0x00) < 0 ||
        write_reg(0x4E, 0x2C) < 0 ||
        write_reg(0xFF, 0x00) < 0 ||
        write_reg(0xB6, 0xB4) < 0){
        return -1;
    }

    int first_spad = 0;

    if (spad_type == 1){
        first_spad = 12;
    }

    int enabled = 0;

    //enable required SPADs
    for (int i = 0; i < 48; i++){

        int byte = i / 8;
        int bit = i % 8;

        if (i < first_spad || enabled == spad_count){
            spad_map[byte] &= ~(1u << bit);
        }
        else if (spad_map[byte] & (1u << bit)){
            enabled++;
        }
    }

    if (enabled != spad_count){
        return -1;
    }

    //write updated map
    for (int i = 0; i < 6; i++){
        if (write_reg(TOF_SPAD_ENABLE + i, spad_map[i]) < 0){
            return -1;
        }
    }

    return 0;
}

//////////////////////////////////////////////////////////////////////////////

static int configure_tof(void){

    //default VL53L0X tuning settings
    //first column: register address
    //second column: register value
    const uint8_t settings[][2] = {
        {0xFF, 0x01},
        {0x00, 0x00},
        {0xFF, 0x00},
        {0x09, 0x00},
        {0x10, 0x00},
        {0x11, 0x00},
        {0x24, 0x01},
        {0x25, 0xFF},
        {0x75, 0x00},
        {0xFF, 0x01},
        {0x4E, 0x2C},
        {0x48, 0x00},
        {0x30, 0x20},
        {0xFF, 0x00},
        {0x30, 0x09},
        {0x54, 0x00},
        {0x31, 0x04},
        {0x32, 0x03},
        {0x40, 0x83},
        {0x46, 0x25},
        {0x60, 0x00},
        {0x27, 0x00},
        {0x50, 0x06},
        {0x51, 0x00},
        {0x52, 0x96},
        {0x56, 0x08},
        {0x57, 0x30},
        {0x61, 0x00},
        {0x62, 0x00},
        {0x64, 0x00},
        {0x65, 0x00},
        {0x66, 0xA0},
        {0xFF, 0x01},
        {0x22, 0x32},
        {0x47, 0x14},
        {0x49, 0xFF},
        {0x4A, 0x00},
        {0xFF, 0x00},
        {0x7A, 0x0A},
        {0x7B, 0x00},
        {0x78, 0x21},
        {0xFF, 0x01},
        {0x23, 0x34},
        {0x42, 0x00},
        {0x44, 0xFF},
        {0x45, 0x26},
        {0x46, 0x05},
        {0x40, 0x40},
        {0x0E, 0x06},
        {0x20, 0x1A},
        {0x43, 0x40},
        {0xFF, 0x00},
        {0x34, 0x03},
        {0x35, 0x44},
        {0xFF, 0x01},
        {0x31, 0x04},
        {0x4B, 0x09},
        {0x4C, 0x05},
        {0x4D, 0x04},
        {0xFF, 0x00},
        {0x44, 0x00},
        {0x45, 0x20},
        {0x47, 0x08},
        {0x48, 0x28},
        {0x67, 0x00},
        {0x70, 0x04},
        {0x71, 0x01},
        {0x72, 0xFE},
        {0x76, 0x00},
        {0x77, 0x00},
        {0xFF, 0x01},
        {0x0D, 0x01},
        {0xFF, 0x00},
        {0x80, 0x01},
        {0x01, 0xF8},
        {0xFF, 0x01},
        {0x8E, 0x01},
        {0x00, 0x01},
        {0xFF, 0x00},
        {0x80, 0x00}
    };

    int count = sizeof(settings) / sizeof(settings[0]);

    //write each register configuration
    for (int i = 0; i < count; i++){
        if (write_reg(settings[i][0], settings[i][1]) < 0){
            return -1;
        }
    }

    return 0;
}

//////////////////////////////////////////////////////////////////////////////

static int calibrate_tof(uint8_t config){

    //start ref calibration
    if (write_reg(TOF_RANGE_START, 0x01 | config) < 0){
        return -1;
    }

    uint32_t start = time_us_32();

    //wait for calibration to finish
    while (1){

        int status = read_reg(TOF_INTERRUPT_STATUS);

        if (status < 0){
            return -1;
        }

        if ((status & 0x07) != 0){
            break;
        }

        //check for timeout
        if (time_us_32() - start >= TOF_CAL_TIMEOUT * 1000u){
            return -2;
        }

        sleep_ms(1);
    }

    //clear interrupt, stop calibration
    if (write_reg(TOF_INTERRUPT_CLEAR, 0x01) < 0 ||
        write_reg(TOF_RANGE_START, 0x00) < 0){
        return -1;
    }

    return 0;
}

static int start_tof(void){

    //restore internal ranging configuration
    if (write_reg(0x80, 0x01) < 0 ||
        write_reg(0xFF, 0x01) < 0 ||
        write_reg(0x00, 0x00) < 0 ||
        write_reg(0x91, stop_variable) < 0 ||
        write_reg(0x00, 0x01) < 0 ||
        write_reg(0xFF, 0x00) < 0 ||
        write_reg(0x80, 0x00) < 0){
        return -1;
    }

    //start continuous ranging
    return write_reg(TOF_RANGE_START, 0x02);
}

int init_tof(void){
    sleep_ms(10);

    uint8_t model[1];

    int result = tof_read(TOF_MODEL_IDENTIFY, model, 1);

    if (result != 1){
        if (result < 0){
            return result;
        }
        return -1;
    }

    if (model[0] != 0xEE){
        return -1;
    }

    //configure 2.8V i/o mode
    int value = read_reg(TOF_IO_CONFIG);

    if (value < 0){
        return -1;
    }

    if (write_reg(TOF_IO_CONFIG, value | 0x01) < 0){
        return -1;
    }

    //configure standard i2c mode
    if (write_reg(0x88, 0x00) < 0){
        return -1;
    }

    //access internal ranging configuration
    if (write_reg(0x80, 0x01) < 0 ||
        write_reg(0xFF, 0x01) < 0 ||
        write_reg(0x00, 0x00) < 0){
        return -1;
    }

    value = read_reg(0x91);

    if (value < 0){
        return -1;
    }

    stop_variable = (uint8_t)value;

    //restore normal reg access
    if (write_reg(0x00, 0x01) < 0 ||
        write_reg(0xFF, 0x00) < 0 ||
        write_reg(0x80, 0x00) < 0){
        return -1;
    }

    //configure signal rate checks
    value = read_reg(TOF_MSRC_CONFIG);

    if (value < 0){
        return -1;
    }

    if (write_reg(TOF_MSRC_CONFIG, value | 0x12) < 0 ||
        write_reg(0x44, 0x00) < 0 ||
        write_reg(0x45, 0x20) < 0 ||
        write_reg(TOF_SEQUENCE_CONFIG, 0xFF) < 0){
        return -1;
    }

    //configure reference SPADs
    result = configure_spads();

    if (result < 0){
        return result;
    }

    //load default tuning settings
    result = configure_tof();

    if (result < 0){
        return result;
    }

    //configure ready status of measurement 
    if (write_reg(TOF_INTERRUPT_CONFIG, 0x04) < 0){
        return -1;
    }

    value = read_reg(TOF_GPIO_MUX);

    if (value < 0){
        return -1;
    }

    if (write_reg(TOF_GPIO_MUX, value & ~0x10) < 0 ||
        write_reg(TOF_INTERRUPT_CLEAR, 0x01) < 0){
        return -1;
    }

    //configure normal ranging sequence
    if (write_reg(TOF_SEQUENCE_CONFIG, 0xE8) < 0){
        return -1;
    }

    //perform vhv calibration
    if (write_reg(TOF_SEQUENCE_CONFIG, 0x01) < 0){
        return -1;
    }

    result = calibrate_tof(0x40);

    if (result < 0){
        return result;
    }

    //phase calibration
    if (write_reg(TOF_SEQUENCE_CONFIG, 0x02) < 0){
        return -1;
    }

    result = calibrate_tof(0x00);

    if (result < 0){
        return result;
    }

    //normal ranging sequence
    if (write_reg(TOF_SEQUENCE_CONFIG, 0xE8) < 0){
        return -1;
    }

    //start continuous ranging
    return start_tof();
}


uint16_t read_distance(void){

    uint8_t status[1];
    uint8_t data[2];

    //check if new measurement available
    int result = tof_read(TOF_INTERRUPT_STATUS, status, 1);

    if (result != 1){
        return TOF_INVALID_DISTANCE;
    }

    //check lower 3 bits of interrupt status
    if ((status[0] & 0x07) == 0){
        return TOF_INVALID_DISTANCE;
    }

    //read distance regs
    result = tof_read(TOF_DISTANCE_REG, data, 2);

    if (result != 2){
        return TOF_INVALID_DISTANCE;
    }

    //combine upper and lower distance bytes
    uint16_t distance = ((uint16_t)data[0] << 8) | data[1];

    //clear sensor interrupt status
    result = tof_write(TOF_INTERRUPT_CLEAR, 0x01);

    if (result != 2){
        return TOF_INVALID_DISTANCE;
    }

    if (distance < 30 || distance > 1000){
        return TOF_INVALID_DISTANCE;
    }

    return distance;
}

 