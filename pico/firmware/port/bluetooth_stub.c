/* Bluetooth LE HID is not ported yet (DP_ENABLE_BT). These keep the app's
 * Bluetooth settings and status icon working in "never" mode. */
#include "bluetooth_task.h"
#include "esp_compat.h"

volatile uint8_t bluetooth_status = BT_DISABLED;
volatile uint32_t bt_pin_code;

void my_bt_init(void)
{
    ESP_LOGW("BT", "Bluetooth not available in this build");
    bluetooth_status = BT_DISABLED;
}

void ble_kb_send(uint8_t *hid_buf) { (void)hid_buf; }
void ble_mouse_send(uint8_t *hid_buf) { (void)hid_buf; }
void ble_mk_send(uint8_t *hid_buf) { (void)hid_buf; }
