/*
 * Bluetooth LE HID (HID over GATT) for duckyPad Pro on the Pico 2 W's CYW43439,
 * using BTstack. Replaces upstream bluetooth_task.c + esp_hid_gap.c, keeping the
 * same interface (bluetooth_task.h) and behaviour:
 *  - advertises as "duckyPad Pro" (HID keyboard appearance)
 *  - LE Secure Connections with bonding; numeric comparison is accepted
 *    automatically and the 6-digit code is shown on the OLED (bt_pin_code)
 *  - report IDs 1 keyboard, 2 media keys, 3 mouse, same report map as upstream
 *  - bonds are stored in the BTstack flash bank at the end of flash
 * Built when DP_ENABLE_BT is ON; otherwise port/bluetooth_stub.c is used.
 */
#include <stdio.h>
#include <string.h>

#include "FreeRTOS.h"
#include "task.h"
#include "pico/cyw43_arch.h"
#include "pico/async_context.h"
#include "btstack.h"
#include "ble/gatt-service/battery_service_server.h"
#include "ble/gatt-service/device_information_service_server.h"
#include "ble/gatt-service/hids_device.h"

#include "bluetooth_task.h"
#include "ds_vm.h"
#include "duckypad.h"   /* generated from bt/duckypad.gatt */

volatile uint8_t bluetooth_status = BT_DISABLED;
volatile uint32_t bt_pin_code;

static const uint8_t hid_report_map[] = {
    // Report ID 1: Keyboard (6KRO)
    0x05, 0x01,        // Usage Page (Generic Desktop Ctrls)
    0x09, 0x06,        // Usage (Keyboard)
    0xA1, 0x01,        // Collection (Application)
    0x85, 0x01,        //   Report ID (1)
    0x05, 0x07,        //   Usage Page (Kbrd/Keypad)
    0x19, 0xE0,        //   Usage Minimum (0xE0) - Modifiers
    0x29, 0xE7,        //   Usage Maximum (0xE7)
    0x15, 0x00,        //   Logical Minimum (0)
    0x25, 0x01,        //   Logical Maximum (1)
    0x75, 0x01,        //   Report Size (1)
    0x95, 0x08,        //   Report Count (8 bits)
    0x81, 0x02,        //   Input (Data,Var,Abs) - Modifier Byte
    
    0x95, 0x01,        //   Report Count (1)
    0x75, 0x08,        //   Report Size (8)
    0x81, 0x01,        //   Input (Const,Array,Abs) - Reserved Byte (Padding)
    
    0x95, 0x06,        //   Report Count (6) - 6KRO
    0x75, 0x08,        //   Report Size (8)
    0x15, 0x00,        //   Logical Minimum (0)
    0x25, 0x94,        //   Logical Maximum (0x94)
    0x05, 0x07,        //   Usage Page (Kbrd/Keypad)
    0x19, 0x00,        //   Usage Minimum (0x00)
    0x29, 0x94,        //   Usage Maximum (0x94)
    0x81, 0x00,        //   Input (Data,Array,Abs) - Key Arrays
    0xC0,              // End Collection

    // Report ID 2: Media Keys
    0x05, 0x0C,        // Usage Page (Consumer)
    0x09, 0x01,        // Usage (Consumer Control)
    0xA1, 0x01,        // Collection (Application)
    0x85, 0x02,        //   Report ID (2)
    0x05, 0x0C,        //   Usage Page (Consumer)
    0x15, 0x00,        //   Logical Minimum (0)
    0x25, 0x01,        //   Logical Maximum (1)
    0x75, 0x01,        //   Report Size (1)
    0x95, 0x08,        //   Report Count (8)
    0x09, 0xB5,        //   Usage (Scan Next Track)
    0x09, 0xB6,        //   Usage (Scan Previous Track)
    0x09, 0xB7,        //   Usage (Stop)
    0x09, 0xB8,        //   Usage (Eject)
    0x09, 0xCD,        //   Usage (Play/Pause)
    0x09, 0xE2,        //   Usage (Mute)
    0x09, 0xE9,        //   Usage (Volume Increment)
    0x09, 0xEA,        //   Usage (Volume Decrement)
    0x81, 0x02,        //   Input (Data,Var,Abs)
    0xC0,              // End Collection

    // Report ID 3: Mouse with Horizontal Scroll
    0x05, 0x01,        // Usage Page (Generic Desktop Ctrls)
    0x09, 0x02,        // Usage (Mouse)
    0xA1, 0x01,        // Collection (Application)
    0x85, 0x03,        //   Report ID (3)
    0x09, 0x01,        //   Usage (Pointer)
    0xA1, 0x00,        //   Collection (Physical)
    0x05, 0x09,        //     Usage Page (Button)
    0x19, 0x01,        //     Usage Minimum (0x01)
    0x29, 0x03,        //     Usage Maximum (0x03)
    0x15, 0x00,        //     Logical Minimum (0)
    0x25, 0x01,        //     Logical Maximum (1)
    0x95, 0x03,        //     Report Count (3)
    0x75, 0x01,        //     Report Size (1)
    0x81, 0x02,        //     Input (Data,Var,Abs) - 3 Buttons
    0x95, 0x01,        //     Report Count (1)
    0x75, 0x05,        //     Report Size (5)
    0x81, 0x03,        //     Input (Const,Var,Abs) - Padding
    0x05, 0x01,        //     Usage Page (Generic Desktop Ctrls)
    0x09, 0x30,        //     Usage (X)
    0x09, 0x31,        //     Usage (Y)
    0x09, 0x38,        //     Usage (Wheel - Vertical)
    0x15, 0x81,        //     Logical Minimum (-127)
    0x25, 0x7F,        //     Logical Maximum (127)
    0x75, 0x08,        //     Report Size (8)
    0x95, 0x03,        //     Report Count (3)
    0x81, 0x06,        //     Input (Data,Var,Rel)
    0x05, 0x0C,        //     Usage Page (Consumer)
    0x0A, 0x38, 0x02,  //     Usage (AC Pan - Horizontal Scroll)
    0x15, 0x81,        //     Logical Minimum (-127)
    0x25, 0x7F,        //     Logical Maximum (127)
    0x75, 0x08,        //     Report Size (8)
    0x95, 0x01,        //     Report Count (1)
    0x81, 0x06,        //     Input (Data,Var,Rel)
    0xC0,              //   End Collection
    0xC0               // End Collection
};

#define REPORT_ID_KEYBOARD 1
#define REPORT_ID_MEDIA    2
#define REPORT_ID_MOUSE    3
#define KEYBOARD_REPORT_LEN 8
#define MEDIA_REPORT_LEN    1
#define MOUSE_REPORT_LEN    5

static hids_device_report_t report_storage[4];
static hci_con_handle_t con_handle = HCI_CON_HANDLE_INVALID;
static btstack_packet_callback_registration_t hci_event_reg;
static btstack_packet_callback_registration_t sm_event_reg;
static bool bt_started;

/* ---- outgoing report queue: app tasks produce, the BTstack context consumes ---- */
#define QUEUE_LEN 32
typedef struct { uint8_t id, len, data[8]; } pending_report_t;
static pending_report_t queue[QUEUE_LEN];
static volatile uint8_t q_head, q_tail;

static bool queue_push(uint8_t id, const uint8_t *data, uint8_t len)
{
    bool ok = false;
    taskENTER_CRITICAL();
    uint8_t next = (q_head + 1) % QUEUE_LEN;
    if (next != q_tail) {
        queue[q_head].id = id;
        queue[q_head].len = len;
        memcpy(queue[q_head].data, data, len);
        q_head = next;
        ok = true;
    }
    taskEXIT_CRITICAL();
    return ok;
}

static bool queue_pop(pending_report_t *out)
{
    bool ok = false;
    taskENTER_CRITICAL();
    if (q_tail != q_head) {
        *out = queue[q_tail];
        q_tail = (q_tail + 1) % QUEUE_LEN;
        ok = true;
    }
    taskEXIT_CRITICAL();
    return ok;
}

static void queue_clear(void)
{
    taskENTER_CRITICAL();
    q_head = q_tail = 0;
    taskEXIT_CRITICAL();
}

/* ---- advertising ---- */
static const uint8_t adv_data[] = {
    0x02, BLUETOOTH_DATA_TYPE_FLAGS, 0x06,
    0x0d, BLUETOOTH_DATA_TYPE_COMPLETE_LOCAL_NAME, 'd','u','c','k','y','P','a','d',' ','P','r','o',
    0x03, BLUETOOTH_DATA_TYPE_COMPLETE_LIST_OF_16_BIT_SERVICE_CLASS_UUIDS,
          ORG_BLUETOOTH_SERVICE_HUMAN_INTERFACE_DEVICE & 0xff, ORG_BLUETOOTH_SERVICE_HUMAN_INTERFACE_DEVICE >> 8,
    0x03, BLUETOOTH_DATA_TYPE_APPEARANCE, 0xC1, 0x03,
};

static void packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size)
{
    (void)channel; (void)size;
    if (packet_type != HCI_EVENT_PACKET)
        return;

    switch (hci_event_packet_get_type(packet)) {
    case BTSTACK_EVENT_STATE:
        if (btstack_event_state_get_state(packet) == HCI_STATE_WORKING)
            bluetooth_status = BT_DISCOVERABLE;
        break;

    case HCI_EVENT_DISCONNECTION_COMPLETE:
        con_handle = HCI_CON_HANDLE_INVALID;
        queue_clear();
        bluetooth_status = BT_DISCOVERABLE;   /* BTstack resumes advertising by itself */
        break;

    case SM_EVENT_JUST_WORKS_REQUEST:
        sm_just_works_confirm(sm_event_just_works_request_get_handle(packet));
        break;

    case SM_EVENT_NUMERIC_COMPARISON_REQUEST:
        /* Same as upstream: show the code, accept it */
        bt_pin_code = sm_event_numeric_comparison_request_get_passkey(packet);
        sm_numeric_comparison_confirm(sm_event_numeric_comparison_request_get_handle(packet));
        break;

    case SM_EVENT_PASSKEY_DISPLAY_NUMBER:
        bt_pin_code = sm_event_passkey_display_number_get_passkey(packet);
        break;

    case HCI_EVENT_HIDS_META:
        switch (hci_event_hids_meta_get_subevent_code(packet)) {
        case HIDS_SUBEVENT_INPUT_REPORT_ENABLE:
            con_handle = hids_subevent_input_report_enable_get_con_handle(packet);
            if (hids_subevent_input_report_enable_get_enable(packet))
                bluetooth_status = BT_CONNECTED;
            break;
        case HIDS_SUBEVENT_BOOT_KEYBOARD_INPUT_REPORT_ENABLE:
            con_handle = hids_subevent_boot_keyboard_input_report_enable_get_con_handle(packet);
            bluetooth_status = BT_CONNECTED;
            break;
        case HIDS_SUBEVENT_SET_REPORT:
            /* keyboard LEDs (num/caps/scroll lock), like the USB output report */
            if (hids_subevent_set_report_get_report_id(packet) == REPORT_ID_KEYBOARD &&
                hids_subevent_set_report_get_report_length(packet) >= 1)
                kb_led_status = hids_subevent_set_report_get_report_data(packet)[0];
            break;
        case HIDS_SUBEVENT_CAN_SEND_NOW: {
            pending_report_t r;
            if (queue_pop(&r)) {
                hids_device_send_input_report_for_id(con_handle, r.id, r.data, r.len);
                if (q_tail != q_head)
                    hids_device_request_can_send_now_event(con_handle);
            }
            break;
        }
        default:
            break;
        }
        break;

    default:
        break;
    }
}

static void bt_setup(void)
{
    l2cap_init();
    sm_init();
    sm_set_io_capabilities(IO_CAPABILITY_DISPLAY_YES_NO);
    sm_set_authentication_requirements(SM_AUTHREQ_SECURE_CONNECTION | SM_AUTHREQ_MITM_PROTECTION | SM_AUTHREQ_BONDING);

    att_server_init(profile_data, NULL, NULL);
    battery_service_server_init(100);
    device_information_service_server_set_manufacturer_name("dekuNukem");
    device_information_service_server_set_model_number("duckyPad Pro (RP2350)");
    device_information_service_server_set_pnp_id(0x02, 0x16C0, 0x05DF, 0x0100);
    device_information_service_server_init();

    hids_device_init_with_storage(0, hid_report_map, sizeof(hid_report_map),
                                  sizeof(report_storage) / sizeof(report_storage[0]), report_storage);

    uint16_t adv_int_min = 0x0030, adv_int_max = 0x0030;
    bd_addr_t null_addr = { 0 };
    gap_advertisements_set_params(adv_int_min, adv_int_max, 0, 0, null_addr, 0x07, 0x00);
    gap_advertisements_set_data(sizeof(adv_data), (uint8_t *)adv_data);
    gap_advertisements_enable(1);

    hci_event_reg.callback = &packet_handler;
    hci_add_event_handler(&hci_event_reg);
    sm_event_reg.callback = &packet_handler;
    sm_add_event_handler(&sm_event_reg);
    hids_device_register_packet_handler(packet_handler);

    hci_power_control(HCI_POWER_ON);
}

void my_bt_init(void)
{
    if (bt_started)
        return;
    /* The radio's interrupt and the BTstack/async_context task are set up on
     * the core that calls cyw43_arch_init(): make that core 0, next to USB. */
    UBaseType_t old_affinity = vTaskCoreAffinityGet(NULL);
    vTaskCoreAffinitySet(NULL, 1u << 0);
    taskYIELD();
    int err = cyw43_arch_init();
    vTaskCoreAffinitySet(NULL, old_affinity);
    if (err) {
        printf("BT: cyw43 init failed (%d)\n", err);
        bluetooth_status = BT_DISABLED;
        return;
    }
    async_context_t *ctx = cyw43_arch_async_context();
    async_context_acquire_lock_blocking(ctx);
    bt_setup();
    async_context_release_lock(ctx);
    bt_started = true;
    bluetooth_status = BT_DISCOVERABLE;
}

static void send_report(uint8_t id, const uint8_t *data, uint8_t len)
{
    if (!bt_started || bluetooth_status != BT_CONNECTED || con_handle == HCI_CON_HANDLE_INVALID)
        return;
    if (!queue_push(id, data, len))
        return;     /* queue full: drop, the host would see a stuck key otherwise anyway */
    async_context_t *ctx = cyw43_arch_async_context();
    async_context_acquire_lock_blocking(ctx);
    hids_device_request_can_send_now_event(con_handle);
    async_context_release_lock(ctx);
}

void ble_kb_send(uint8_t *hid_buf)    { send_report(REPORT_ID_KEYBOARD, hid_buf, KEYBOARD_REPORT_LEN); }
void ble_mouse_send(uint8_t *hid_buf) { send_report(REPORT_ID_MOUSE, hid_buf, MOUSE_REPORT_LEN); }
void ble_mk_send(uint8_t *hid_buf)    { send_report(REPORT_ID_MEDIA, hid_buf, MEDIA_REPORT_LEN); }

/* "Erase BT pairings" in the settings menu (upstream calls nvs_flash_erase()).
 * Wipes the BTstack bond storage; the app reboots right after. */
#include "pico/btstack_flash_bank.h"
#include "pico/flash.h"
#include "hardware/flash.h"

static void erase_bond_bank(void *arg)
{
    (void)arg;
    flash_range_erase(PICO_FLASH_BANK_STORAGE_OFFSET, PICO_FLASH_BANK_TOTAL_SIZE);
}

void dp_bt_erase_bonds(void)
{
    flash_safe_execute(erase_bond_bank, NULL, 1000);
}
