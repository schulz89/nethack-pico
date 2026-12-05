#include "hw_config.h"

/* PicoCalc v2.0 microSD on SPI0, separate from display and PSRAM. */
static spi_t sd_spi = {
    .hw_inst = spi0,
    .miso_gpio = 16,
    .mosi_gpio = 19,
    .sck_gpio = 18,
    .baud_rate = 12000000,
};

static sd_card_t card = {
    .pcName = "0:",
    .spi = &sd_spi,
    .ss_gpio = 17,
};

size_t sd_get_num(void) { return 1; }
sd_card_t *sd_get_by_num(size_t index) { return index == 0 ? &card : NULL; }
size_t spi_get_num(void) { return 1; }
spi_t *spi_get_by_num(size_t index) { return index == 0 ? &sd_spi : NULL; }
