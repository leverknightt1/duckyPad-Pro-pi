/* System-level ESP-IDF calls: restart, reset reason, random, MAC, NVS, LEDC, wall clock. */
#include <sys/time.h>
#include <time.h>
#include "esp_compat.h"
#include "driver/ledc.h"
#include "driver/gpio.h"
#include "hardware/watchdog.h"
#include "hardware/pwm.h"
#include "hardware/gpio.h"
#include "hardware/clocks.h"
#include "pico/unique_id.h"
#include "pico/rand.h"
#include "pico/aon_timer.h"

void esp_compat_abort(const char *file, int line, esp_err_t err)
{
    printf("ESP_ERROR_CHECK failed: %d at %s:%d\n", err, file, line);
    taskDISABLE_INTERRUPTS();
    for (;;)
        tight_loop_contents();
}

bool dp_ota_reboot_if_pending(void);

void esp_restart(void)
{
    if (!dp_ota_reboot_if_pending())
        watchdog_reboot(0, 0, 0);
    for (;;)
        tight_loop_contents();
}

esp_reset_reason_t esp_reset_reason(void)
{
    /* Upstream only distinguishes power-on (wall clock invalid) from everything else. */
    return watchdog_caused_reboot() ? ESP_RST_SW : ESP_RST_POWERON;
}

uint32_t esp_random(void) { return get_rand_32(); }

void esp_fill_random(void *buf, size_t len)
{
    uint8_t *p = buf;
    while (len) {
        uint32_t r = get_rand_32();
        size_t n = len < 4 ? len : 4;
        memcpy(p, &r, n);
        p += n;
        len -= n;
    }
}

/* RP2350 has a true RNG, so there is nothing to switch on or off. */
void bootloader_random_enable(void) { }
void bootloader_random_disable(void) { }

esp_err_t esp_read_mac(uint8_t *mac, esp_mac_type_t type)
{
    (void)type;
    pico_unique_board_id_t id;
    pico_get_unique_board_id(&id);
    memcpy(mac, &id.id[PICO_UNIQUE_BOARD_ID_SIZE_BYTES - 6], 6);
    return ESP_OK;
}

esp_err_t nvs_flash_init(void) { return ESP_OK; }
#if DP_ENABLE_BT
void dp_bt_erase_bonds(void);
esp_err_t nvs_flash_erase(void) { dp_bt_erase_bonds(); return ESP_OK; }
#else
esp_err_t nvs_flash_erase(void) { return ESP_OK; }
#endif

/* ---------------- LEDC -> PWM (buzzer) ---------------- */
static uint32_t ledc_freq = 1000;
static int ledc_rp = -1;
static uint32_t ledc_bits = 13;

esp_err_t ledc_timer_config(const ledc_timer_config_t *cfg)
{
    ledc_freq = cfg->freq_hz;
    ledc_bits = cfg->duty_resolution;
    return ESP_OK;
}

esp_err_t ledc_channel_config(const ledc_channel_config_t *cfg)
{
    ledc_rp = esp_gpio_to_rp(cfg->gpio_num);
    if (ledc_rp < 0)
        return ESP_ERR_INVALID_ARG;
    gpio_set_function(ledc_rp, GPIO_FUNC_PWM);
    uint slice = pwm_gpio_to_slice_num(ledc_rp);
    uint32_t top = (1u << ledc_bits) - 1;
    float div = (float)clock_get_hz(clk_sys) / ((float)ledc_freq * (top + 1));
    if (div < 1.0f) div = 1.0f;
    pwm_config c = pwm_get_default_config();
    pwm_config_set_clkdiv(&c, div);
    pwm_config_set_wrap(&c, top);
    pwm_init(slice, &c, true);
    pwm_set_gpio_level(ledc_rp, cfg->duty);
    return ESP_OK;
}

static uint32_t ledc_pending_duty;
esp_err_t ledc_set_duty(ledc_mode_t mode, ledc_channel_t ch, uint32_t duty)
{
    (void)mode; (void)ch;
    ledc_pending_duty = duty;
    return ESP_OK;
}

esp_err_t ledc_update_duty(ledc_mode_t mode, ledc_channel_t ch)
{
    (void)mode; (void)ch;
    if (ledc_rp >= 0)
        pwm_set_gpio_level(ledc_rp, ledc_pending_duty);
    return ESP_OK;
}

/* ---------------- wall clock on the always-on timer ----------------
 * The PC app sets the time over HID. The AON timer keeps running across
 * software and watchdog reboots, like the ESP32's RTC. */
int _gettimeofday(struct timeval *tv, void *tz)
{
    (void)tz;
    if (!tv)
        return 0;
    struct timespec ts = { 0 };
    if (aon_timer_is_running())
        aon_timer_get_time(&ts);
    tv->tv_sec = ts.tv_sec;
    tv->tv_usec = ts.tv_nsec / 1000;
    return 0;
}

int settimeofday(const struct timeval *tv, const struct timezone *tz)
{
    (void)tz;
    if (!tv)
        return 0;
    struct timespec ts = { .tv_sec = tv->tv_sec, .tv_nsec = tv->tv_usec * 1000 };
    if (aon_timer_is_running())
        aon_timer_set_time(&ts);
    else
        aon_timer_start(&ts);
    return 0;
}
