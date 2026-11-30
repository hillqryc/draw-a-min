#define TOF_ADDR 0x29

//VL53L0X registers
#define TOF_RANGE_START 0x00
#define TOF_INTERRUPT_CLEAR 0x0B
#define TOF_INTERRUPT_STATUS 0x13
#define TOF_RANGE_STATUS 0x14
#define TOF_DISTANCE_REG 0x1E
#define TOF_MODEL_IDENTIFY 0xC0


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

int init_tof(){
    //initialize and calibrate sensor
}

uint16_t read_distance(){

}
