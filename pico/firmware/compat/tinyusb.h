/* espressif/esp_tinyusb shim: same config struct, installs TinyUSB from the Pico SDK. */
#pragma once
#include "esp_compat.h"
#include "tusb.h"

typedef struct {
    const tusb_desc_device_t *device_descriptor;
    char **string_descriptor;
    int string_descriptor_count;
    bool external_phy;
    const uint8_t *configuration_descriptor;
} tinyusb_config_t;

esp_err_t tinyusb_driver_install(const tinyusb_config_t *config);
esp_err_t tinyusb_driver_uninstall(void);
