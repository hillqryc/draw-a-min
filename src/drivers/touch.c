#include <stdio.h>
#include "touch.h"
#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "pins.h"

#define TOUCH_I2C       i2c0
#define TOUCH_ADDR      0x38

#define FT_REG_NUMTOUCHES  0x02
#define FT_REG_VENDID      0xA8
#define FT_REG_CHIPID      0xA3
#define FT_REG_THRESHOLD   0x80

#define FT_VENDOR_ID       0x11

#define SCREEN_WIDTH      320
#define SCREEN_HEIGHT     240

static bool read_registers(uint8_t reg, uint8_t *buffer, size_t length)
{
    int result;

    result = i2c_write_blocking(
        TOUCH_I2C, TOUCH_ADDR, &reg, 1, true
    );

    if (result != 1) {
        return false;
    }

    result = i2c_read_blocking(
        TOUCH_I2C, TOUCH_ADDR, buffer, length, false
    );

    return result == (int)length;
}

static bool read_register(uint8_t reg, uint8_t *value)
{
    return read_registers(reg, value, 1);
}

static bool write_register(uint8_t reg, uint8_t value)
{
    uint8_t data[2] = {reg, value};

    return i2c_write_blocking(
        TOUCH_I2C, TOUCH_ADDR, data, 2, false
    ) == 2;
}

bool touch_init(void)
{
    i2c_init(TOUCH_I2C, 100 * 1000);

    gpio_set_function(I2C_PIN_SDA, GPIO_FUNC_I2C);
    gpio_set_function(I2C_PIN_SCL, GPIO_FUNC_I2C);

    gpio_pull_up(I2C_PIN_SDA);
    gpio_pull_up(I2C_PIN_SCL);

    sleep_ms(100);

    uint8_t vendor_id;
    uint8_t chip_id;

    if (!read_register(FT_REG_VENDID, &vendor_id)) {
        return false;
    }

    if (!read_register(FT_REG_CHIPID, &chip_id)) {
        return false;
    }

    printf("Touch vendor ID: 0x%02X\n", vendor_id);
    printf("Touch chip ID: 0x%02X\n", chip_id);

    if (vendor_id != FT_VENDOR_ID) {
        return false;
    }

    if (chip_id != 0x06 &&
        chip_id != 0x36 &&
        chip_id != 0x64) {
        return false;
    }

    // Match Adafruit's default touch threshold.
    write_register(FT_REG_THRESHOLD, 128);

    return true;
}

bool touch_read(bool *down, int *x, int *y)
{
    if (down == NULL || x == NULL || y == NULL) {
        return false;
    }

    uint8_t data[16];

    // Adafruit reads 16 bytes starting at register 0x00.
    if (!read_registers(0x00, data, sizeof(data))) {
        *down = false;
        return false;
    }

    uint8_t touch_count = data[FT_REG_NUMTOUCHES];

    if (touch_count == 0 || touch_count > 2) {
        *down = false;
        return true;
    }

    // First touch point, following Adafruit's register layout.
    int raw_x = ((data[3] & 0x0F) << 8) | data[4];
    int raw_y = ((data[5] & 0x0F) << 8) | data[6];

    // Keep the existing landscape coordinate transformation
    // for the first hardware test.
    int screen_x = 319 - raw_y;
    int screen_y = raw_x;

    if (screen_x < 0) screen_x = 0;
    if (screen_x >= SCREEN_WIDTH) screen_x = SCREEN_WIDTH - 1;

    if (screen_y < 0) screen_y = 0;
    if (screen_y >= SCREEN_HEIGHT) screen_y = SCREEN_HEIGHT - 1;

    *x = screen_x;
    *y = screen_y;
    *down = true;

    return true;
}
