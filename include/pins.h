#pragma once 

#ifndef PINS_H
#define PINS_H

#define TFT_SPI_INST spi0
#define TFT_PIN_SCK  34
#define TFT_PIN_MOSI 35
#define TFT_PIN_MISO 32
#define TFT_PIN_CS   33
#define TFT_PIN_DC   37
#define TFT_PIN_RST  38

#define SD_PIN_CS 39

#define TFT_SPI_BAUD (20u * 1000u * 1000u)

#define BTN_PIN_REC   8
#define BTN_PIN_PLAY  9
#define BTN_PIN_CLEAR 10

#define I2C_SDA 2
#define I2C_SCL 3
#define TOUCH_PIN_INT 20

#define TOUCH_SDA 4
#define TOUCH_SCL 5
#define TOUCH_I2C i2c0

#endif