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

#ifdef NH_SD_NO_DMA
/* Poll the SPI peripheral instead of waiting for DMA completion. This
 * avoids the SD scan stall observed after pelrun launches on Pico 2. */
bool __wrap_spi_transfer(spi_t *spi, const uint8_t *tx, uint8_t *rx, size_t length)
{
    int transferred;
    if (tx && rx)
        transferred = spi_write_read_blocking(spi->hw_inst, tx, rx, length);
    else if (tx)
        transferred = spi_write_blocking(spi->hw_inst, tx, length);
    else
        transferred = spi_read_blocking(spi->hw_inst, SPI_FILL_CHAR, rx, length);
    return transferred >= 0 && (size_t)transferred == length;
}
#endif
