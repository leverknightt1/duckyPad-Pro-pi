/* esp_tinyusb MSC storage shim: exposes the SD card as a USB drive (port/usb_msc.c). */
#pragma once
#include "esp_compat.h"
#include "sdmmc_cmd.h"

typedef struct { struct { bool is_mounted; } mount_changed_data; } tinyusb_msc_event_t;
typedef void (*tusb_msc_callback_t)(tinyusb_msc_event_t *event);
typedef struct {
    sdmmc_card_t *card;
    tusb_msc_callback_t callback_mount_changed;
    struct { int max_files; } mount_config;
} tinyusb_msc_sdmmc_config_t;

esp_err_t tinyusb_msc_storage_init_sdmmc(const tinyusb_msc_sdmmc_config_t *config);
esp_err_t tinyusb_msc_storage_mount(const char *base_path);
