/* espressif/led_strip shim, backed by a PIO WS2812 program (led_strip_compat.c). */
#pragma once
#include "esp_compat.h"

typedef struct led_strip_t *led_strip_handle_t;
typedef struct { int strip_gpio_num; uint32_t max_leds; } led_strip_config_t;
typedef struct { uint32_t resolution_hz; } led_strip_rmt_config_t;

esp_err_t led_strip_new_rmt_device(const led_strip_config_t *cfg, const led_strip_rmt_config_t *rmt, led_strip_handle_t *out);
esp_err_t led_strip_set_pixel(led_strip_handle_t strip, uint32_t index, uint32_t r, uint32_t g, uint32_t b);
esp_err_t led_strip_refresh(led_strip_handle_t strip);
esp_err_t led_strip_clear(led_strip_handle_t strip);
