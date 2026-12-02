#pragma once
// ---------------------------------------------------------------------------
// Pin map for Person 3 hardware.
// Taken from Drawamin.kicad_sch (rev 1, dated 2026-11-05). The schematic is
// the source here, not the PCB layout, so still beep out each net on the
// physical board before trusting it.
// ---------------------------------------------------------------------------

// TFT on SPI0 (EYESPI breakout J10). On the RP2350B, GPIO32 is SPI0 RX,
// GPIO33 is SPI0 CSn, GPIO34 is SPI0 SCK and GPIO35 is SPI0 TX, so these four
// nets all belong to spi0 and the SDK function selection below is valid.
#define TFT_SPI_INST   spi0
#define TFT_PIN_SCK    34   // J10 pin 4
#define TFT_PIN_MOSI   35   // J10 pin 5
#define TFT_PIN_MISO   32   // J10 pin 6 (only needed for microSD reads)
#define TFT_PIN_CS     33   // J10 pin 9 (driven as plain GPIO by tft.c)
#define TFT_PIN_DC     37   // J10 pin 7
#define TFT_PIN_RST    38   // J10 pin 8
// J10 pin 2 (LITE, backlight) is a no-connect in the schematic, so the
// firmware cannot dim or switch the backlight.

// microSD chip select on J11 pin 1; shares SPI0 with the TFT (optional feature).
#define SD_PIN_CS      39

// SPI clock. ILI9341 is happy at 20 MHz; try 40 MHz once wiring is proven.
#define TFT_SPI_BAUD   (20u * 1000u * 1000u)

// Buttons SW1-SW3: each switch pulls its GPIO to GND. The schematic adds a
// 10k pull-up to 3V3 (R70-R72) and a 100 nF cap to GND (C70-C72) on each line,
// so presses read low. Enabling the internal pull-up as well is harmless.
#define BTN_PIN_REC    8    // SW1
#define BTN_PIN_PLAY   9    // SW2
#define BTN_PIN_CLEAR  10   // SW3

// ---------------------------------------------------------------------------
// Reference only (owned by Person 2, shared with you at integration time).
// Touch controller and VL53L0X sit on the same I2C0 bus, with 6.8k pull-ups
// to 3V3 on both lines (R40, R41).
// ---------------------------------------------------------------------------
#define I2C_PIN_SDA        4
#define I2C_PIN_SCL        5
#define TOUCH_PIN_INT      20   // J11 pin 6
#define TOF_PIN_XSHUT      6
#define TOF_PIN_INT        7
