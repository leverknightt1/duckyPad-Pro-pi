/* SD card mount (replaces the ESP-IDF SDMMC + VFS version). */
#include "ff.h"
#include "sd_task.h"
#include "esp_compat.h"
#include "hw_config.h"
#include "sd_card.h"

static const char *SD_TAG = "SD";
sdmmc_card_t *my_sd_card;

uint8_t sd_init(void)
{
    if (!sd_init_driver()) {
        ESP_LOGE(SD_TAG, "driver init failed");
        return 1;
    }
    sd_card_t *card = sd_get_by_num(0);
    if (!sd_card_detect(card)) {
        ESP_LOGE(SD_TAG, "no card");
        return 1;
    }
    FRESULT fr = f_mount(&card->state.fatfs, "0:", 1);
    if (fr != FR_OK) {
        ESP_LOGE(SD_TAG, "mount failed: %d", fr);
        return 1;
    }
    f_chdrive("0:");
    my_sd_card = card;
    ESP_LOGI(SD_TAG, "mounted, %lu sectors", (unsigned long)card->get_num_sectors(card));
    return 0;
}
