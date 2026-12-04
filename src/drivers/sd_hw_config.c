#include <stddef.h>

#include "hw_config.h"
#include "sd_card.h"
#include "pins.h"

static spi_t sd_spi = {
    .hw_inst = TFT_SPI_INST,
    .miso_gpio = TFT_PIN_MISO,
    .mosi_gpio = TFT_PIN_MOSI,
    .sck_gpio = TFT_PIN_SCK,
    .baud_rate = 12500000,
    .spi_mode = 0,
};

static sd_spi_if_t sd_spi_if = {
    .spi = &sd_spi,
    .ss_gpio = SD_PIN_CS,
};

static sd_card_t sd_card = {
    .type = SD_IF_SPI,
    .spi_if_p = &sd_spi_if,
    .use_card_detect = false,
};

size_t sd_get_num(void)
{
    return 1;
}

sd_card_t *sd_get_by_num(size_t num)
{
    return (num == 0) ? &sd_card : NULL;
}
