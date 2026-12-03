/* Shared SPI0 bus: SD card (via no-OS-FatFS) and OLED (via the ESP-IDF spi_master shim). */
#pragma once
#include "SPI/my_spi.h"

#define DP_SD_SPI_HZ   (25 * 1000 * 1000)

spi_t *dp_shared_spi(void);
