/* esp_tinyusb's tinyusb_driver_install() on the Pico SDK's TinyUSB.
 * The app hands over descriptors at runtime (HID-only or HID+MSC), so the
 * TinyUSB descriptor callbacks just return whatever was installed. */
#include "tinyusb.h"
#include "FreeRTOS.h"
#include "task.h"

static const tinyusb_config_t *active;
static TaskHandle_t usb_task_handle;

const uint8_t *tud_descriptor_device_cb(void)
{
    return (const uint8_t *)active->device_descriptor;
}

const uint8_t *tud_descriptor_configuration_cb(uint8_t index)
{
    (void)index;
    return active->configuration_descriptor;
}

const uint16_t *tud_descriptor_string_cb(uint8_t index, uint16_t langid)
{
    (void)langid;
    static uint16_t desc[64];
    uint8_t len;
    if (index == 0) {
        desc[1] = 0x0409;
        len = 1;
    } else {
        if (index >= active->string_descriptor_count)
            return NULL;
        const char *s = active->string_descriptor[index];
        len = (uint8_t)strlen(s);
        if (len > 62)
            len = 62;
        for (uint8_t i = 0; i < len; i++)
            desc[1 + i] = (uint8_t)s[i];
    }
    desc[0] = (uint16_t)((TUSB_DESC_STRING << 8) | (2 * len + 2));
    return desc;
}

static void usb_device_task(void *arg)
{
    (void)arg;
    tud_init(0);
    for (;;)
        tud_task();     /* blocks on TinyUSB's FreeRTOS event queue */
}

esp_err_t tinyusb_driver_install(const tinyusb_config_t *config)
{
    static tinyusb_config_t copy;
    copy = *config;
    active = &copy;
    if (usb_task_handle)
        return ESP_OK;
    if (xTaskCreate(usb_device_task, "usb", 4096, NULL, configMAX_PRIORITIES - 2, &usb_task_handle) != pdPASS)
        return ESP_ERR_NO_MEM;
    /* USB stack lives on core 0 next to its IRQ; the app's heavy tasks go to core 1 */
    vTaskCoreAffinitySet(usb_task_handle, 1u << 0);
    return ESP_OK;
}

esp_err_t tinyusb_driver_uninstall(void)
{
    tud_disconnect();
    return ESP_OK;
}
