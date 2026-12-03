/* TinyUSB device configuration: one HID interface (keyboard, consumer, mouse, raw pipe)
 * plus optional MSC for the "USB drive" mode, matching the ESP32 build. */
#ifndef TUSB_CONFIG_H
#define TUSB_CONFIG_H

#define CFG_TUSB_RHPORT0_MODE   OPT_MODE_DEVICE
#undef CFG_TUSB_OS
#define CFG_TUSB_OS             OPT_OS_FREERTOS
#define CFG_TUSB_OS_INC_PATH    /* FreeRTOS headers are on the include path */
#define CFG_TUSB_MEM_ALIGN      __attribute__ ((aligned(4)))
#define CFG_TUD_ENDPOINT0_SIZE  64

#define CFG_TUD_HID             1
#define CFG_TUD_MSC             1
#define CFG_TUD_CDC             0
#define CFG_TUD_MIDI            0
#define CFG_TUD_VENDOR          0

#define CFG_TUD_HID_EP_BUFSIZE  64
/* The upstream firmware raised this to 4096 for faster drive mode. RP2350 is
 * full-speed USB only, so 4 KB per transfer is plenty. */
#define CFG_TUD_MSC_EP_BUFSIZE  4096

#endif
