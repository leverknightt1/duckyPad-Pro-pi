/* espressif/led_strip API on a PIO state machine (WS2812B, GRB order). */
#include <stdlib.h>
#include "led_strip.h"
#include "driver/gpio.h"
#include "hardware/pio.h"
#include "hardware/clocks.h"
#include "ws2812.pio.h"

struct led_strip_t {
    PIO pio;
    uint sm;
    uint32_t count;
    uint32_t *grb;
};

esp_err_t led_strip_new_rmt_device(const led_strip_config_t *cfg, const led_strip_rmt_config_t *rmt, led_strip_handle_t *out)
{
    (void)rmt;
    struct led_strip_t *s = calloc(1, sizeof(*s));
    if (!s)
        return ESP_ERR_NO_MEM;
    s->count = cfg->max_leds;
    s->grb = calloc(s->count, sizeof(uint32_t));
    uint offset;
    if (!pio_claim_free_sm_and_add_program_for_gpio_range(&ws2812_program, &s->pio, &s->sm, &offset,
                                                           esp_gpio_to_rp(cfg->strip_gpio_num), 1, true))
        return ESP_FAIL;
    ws2812_program_init(s->pio, s->sm, offset, esp_gpio_to_rp(cfg->strip_gpio_num), 800000);
    *out = s;
    return ESP_OK;
}

esp_err_t led_strip_set_pixel(led_strip_handle_t s, uint32_t i, uint32_t r, uint32_t g, uint32_t b)
{
    if (i >= s->count)
        return ESP_ERR_INVALID_ARG;
    s->grb[i] = ((g & 0xff) << 16) | ((r & 0xff) << 8) | (b & 0xff);
    return ESP_OK;
}

esp_err_t led_strip_refresh(led_strip_handle_t s)
{
    for (uint32_t i = 0; i < s->count; i++)
        pio_sm_put_blocking(s->pio, s->sm, s->grb[i] << 8u);
    return ESP_OK;
}

esp_err_t led_strip_clear(led_strip_handle_t s)
{
    for (uint32_t i = 0; i < s->count; i++)
        s->grb[i] = 0;
    return led_strip_refresh(s);
}
