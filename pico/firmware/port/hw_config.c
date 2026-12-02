/* SD card + shared SPI bus description for the no-OS-FatFS library. */
#include "hw_config.h"
#include "board_pins.h"
#include "spi_bus.h"

static spi_t shared_spi = {
    .hw_inst = DP_SPI,
    .miso_gpio = DP_SPI_MISO,
    .mosi_gpio = DP_SPI_MOSI,
    .sck_gpio = DP_SPI_SCK,
    .baud_rate = DP_SD_SPI_HZ,
    .spi_mode = 0,
};

static sd_spi_if_t sd_spi_if = {
    .spi = &shared_spi,
    .ss_gpio = DP_SD_CS,
};

static sd_card_t sd_card = {
    .type = SD_IF_SPI,
    .spi_if_p = &sd_spi_if,
    .use_card_detect = true,
    .card_detect_gpio = DP_SD_DETECT,
    .card_detected_true = 0,        /* detect switch closes to GND when a card is in */
    .card_detect_use_pull = true,
    .card_detect_pull_hi = true,
};

size_t sd_get_num(void) { return 1; }

sd_card_t *sd_get_by_num(size_t num)
{
    return num == 0 ? &sd_card : NULL;
}

spi_t *dp_shared_spi(void) { return &shared_spi; }
