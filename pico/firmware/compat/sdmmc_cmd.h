/* The SD card is driven by the no-OS-FatFS library; app code only passes the handle around. */
#pragma once
#include "esp_compat.h"
typedef struct sd_card_t sdmmc_card_t;
