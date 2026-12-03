/*
 * ESP-IDF compatibility layer for the RP2350 port.
 *
 * The upstream duckyPad Pro application code (app/) is written against
 * ESP-IDF. Rather than rewriting it, this header (and the small shim headers
 * that include it, named after the ESP-IDF headers) maps the handful of
 * ESP-IDF APIs it uses onto the Pico SDK and FreeRTOS. Keeping app/ close to
 * upstream makes it easy to merge future upstream firmware releases.
 *
 * GPIO numbers: app code uses ESP32-S3 GPIO numbers. gpio_compat.c translates
 * them to RP2350 pins via esp_gpio_to_rp() (see board_pins.h).
 */
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---------------- errors ---------------- */
typedef int esp_err_t;
#define ESP_OK                0
#define ESP_FAIL              -1
#define ESP_ERR_NO_MEM        0x101
#define ESP_ERR_INVALID_ARG   0x102
#define ESP_ERR_INVALID_STATE 0x103
#define ESP_ERR_NOT_FOUND     0x105
#define ESP_ERR_NVS_NO_FREE_PAGES     0x1100
#define ESP_ERR_NVS_NEW_VERSION_FOUND 0x1110

#define ESP_ERROR_CHECK(x) do { esp_err_t __e = (x); if (__e != ESP_OK) esp_compat_abort(__FILE__, __LINE__, __e); } while (0)
void esp_compat_abort(const char *file, int line, esp_err_t err);

/* ---------------- logging ---------------- */
#ifndef DP_LOG_ENABLE
#define DP_LOG_ENABLE 1
#endif
#if DP_LOG_ENABLE
#define ESP_LOGE(tag, fmt, ...) printf("E %s: " fmt "\n", tag, ##__VA_ARGS__)
#define ESP_LOGW(tag, fmt, ...) printf("W %s: " fmt "\n", tag, ##__VA_ARGS__)
#define ESP_LOGI(tag, fmt, ...) printf("I %s: " fmt "\n", tag, ##__VA_ARGS__)
#else
#define ESP_LOGE(tag, fmt, ...) do { } while (0)
#define ESP_LOGW(tag, fmt, ...) do { } while (0)
#define ESP_LOGI(tag, fmt, ...) do { } while (0)
#endif
#define ESP_LOGD(tag, fmt, ...) do { } while (0)
#define ESP_LOGV(tag, fmt, ...) do { } while (0)
#define ESP_EARLY_LOGD(tag, fmt, ...) do { } while (0)

/* ---------------- attributes ---------------- */
/* Survives a watchdog/software reboot, like RTC_NOINIT_ATTR on ESP32 */
#define RTC_NOINIT_ATTR __attribute__((section(".uninitialized_data")))
#define IRAM_ATTR
#define BIT64(n) (1ULL << (n))
#define BIT(n)   (1UL << (n))

/* ---------------- FreeRTOS spellings used by ESP-IDF ---------------- */
#ifndef pdTICKS_TO_MS
#define pdTICKS_TO_MS(t) ((uint32_t)(((uint64_t)(t) * 1000u) / configTICK_RATE_HZ))
#endif
/* ESP-IDF allows portYIELD_FROM_ISR() with no argument */
#undef portYIELD_FROM_ISR
#define portYIELD_FROM_ISR(...) do { BaseType_t dp_yield_ = 1; __VA_OPT__(dp_yield_ = (__VA_ARGS__);) portEND_SWITCHING_ISR(dp_yield_); } while (0)

/* ---------------- system ---------------- */
typedef enum {
    ESP_RST_UNKNOWN, ESP_RST_POWERON, ESP_RST_EXT, ESP_RST_SW, ESP_RST_PANIC, ESP_RST_INT_WDT,
    ESP_RST_TASK_WDT, ESP_RST_WDT, ESP_RST_DEEPSLEEP, ESP_RST_BROWNOUT, ESP_RST_SDIO,
    ESP_RST_USB, ESP_RST_JTAG, ESP_RST_EFUSE, ESP_RST_PWR_GLITCH, ESP_RST_CPU_LOCKUP,
} esp_reset_reason_t;

void esp_restart(void) __attribute__((noreturn));
esp_reset_reason_t esp_reset_reason(void);
uint32_t esp_random(void);
void esp_fill_random(void *buf, size_t len);
void bootloader_random_enable(void);
void bootloader_random_disable(void);

typedef enum { ESP_MAC_WIFI_STA, ESP_MAC_WIFI_SOFTAP, ESP_MAC_BT, ESP_MAC_ETH } esp_mac_type_t;
esp_err_t esp_read_mac(uint8_t *mac, esp_mac_type_t type);

/* ---------------- NVS (only used to wipe Bluetooth bonds) ---------------- */
esp_err_t nvs_flash_init(void);
esp_err_t nvs_flash_erase(void);

/* ---------------- OTA (firmware update from SD card) ---------------- */
typedef struct { uint32_t address; uint32_t size; const char *label; } esp_partition_t;
typedef uint32_t esp_ota_handle_t;
#define OTA_SIZE_UNKNOWN 0xffffffff
const esp_partition_t *esp_ota_get_next_update_partition(const esp_partition_t *start_from);
esp_err_t esp_ota_begin(const esp_partition_t *partition, size_t image_size, esp_ota_handle_t *out_handle);
esp_err_t esp_ota_write(esp_ota_handle_t handle, const void *data, size_t size);
esp_err_t esp_ota_end(esp_ota_handle_t handle);
esp_err_t esp_ota_set_boot_partition(const esp_partition_t *partition);
esp_err_t esp_ota_mark_app_valid_cancel_rollback(void);

#ifdef __cplusplus
}
#endif
