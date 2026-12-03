/* ESP-IDF GPIO API on the RP2350, with ESP32-S3 -> RP2350 pin translation. */
#include "driver/gpio.h"
#include "hardware/gpio.h"
#include "hardware/irq.h"
#include "board_pins.h"

/* ESP32-S3 GPIO (as used by upstream app code) -> RP2350 GPIO. See pico/docs/pinmap.md.
 * Key matrix and aux buttons are not listed: port/input_task.c drives them directly. */
static const struct { int8_t esp, rp; } pin_map[] = {
    { 1, DP_ENC1_B }, { 2, DP_ENC1_A }, { 4, DP_ENC2_B }, { 5, DP_ENC2_A },
    { 6, DP_SD_DETECT },
    { 10, DP_SPI_MOSI }, { 11, DP_SPI_SCK }, { 12, DP_OLED_DC }, { 13, DP_OLED_RESET }, { 14, DP_OLED_CS },
    { 15, DP_EXP_UART_RX }, { 16, DP_EXP_UART_TX },
    { 34, DP_BUZZER }, { 46, DP_WS2812 },
};

int esp_gpio_to_rp(int esp_gpio)
{
    for (unsigned i = 0; i < sizeof(pin_map) / sizeof(pin_map[0]); i++)
        if (pin_map[i].esp == esp_gpio)
            return pin_map[i].rp;
    return -1;
}

esp_err_t gpio_config(const gpio_config_t *cfg)
{
    for (int esp = 0; esp < 64; esp++) {
        if (!(cfg->pin_bit_mask & BIT64(esp)))
            continue;
        int rp = esp_gpio_to_rp(esp);
        if (rp < 0)
            continue;
        gpio_init(rp);
        gpio_set_dir(rp, cfg->mode == GPIO_MODE_OUTPUT || cfg->mode == GPIO_MODE_INPUT_OUTPUT);
        /* Pull-downs are never used: RP2350 erratum E9 (see pinmap.md) */
        gpio_set_pulls(rp, cfg->pull_up_en, false);
    }
    return ESP_OK;
}

esp_err_t gpio_set_level(gpio_num_t pin, uint32_t level)
{
    int rp = esp_gpio_to_rp(pin);
    if (rp < 0)
        return ESP_ERR_INVALID_ARG;
    gpio_put(rp, level != 0);
    return ESP_OK;
}

int gpio_get_level(gpio_num_t pin)
{
    int rp = esp_gpio_to_rp(pin);
    return rp < 0 ? 0 : gpio_get(rp);
}

static struct { gpio_isr_t fn; void *arg; } isr_table[NUM_BANK0_GPIOS];

/* GPIO interrupts are enabled per core. Do all IRQ setup from core 0 so the
 * callback and the enables end up on the same core whichever core the calling
 * task happens to be running on. */
static UBaseType_t pin_to_core0(void)
{
    if (xTaskGetSchedulerState() != taskSCHEDULER_RUNNING)
        return 0;
    UBaseType_t old = vTaskCoreAffinityGet(NULL);
    vTaskCoreAffinitySet(NULL, 1u << 0);
    taskYIELD();
    return old;
}

static void restore_affinity(UBaseType_t old)
{
    if (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING)
        vTaskCoreAffinitySet(NULL, old);
}

static void gpio_irq_dispatch(uint gpio, uint32_t events)
{
    (void)events;
    if (gpio < NUM_BANK0_GPIOS && isr_table[gpio].fn)
        isr_table[gpio].fn(isr_table[gpio].arg);
}

esp_err_t gpio_install_isr_service(int flags)
{
    (void)flags;
    UBaseType_t old = pin_to_core0();
    gpio_set_irq_callback(gpio_irq_dispatch);
    irq_set_enabled(IO_IRQ_BANK0, true);
    restore_affinity(old);
    return ESP_OK;
}

esp_err_t gpio_isr_handler_add(gpio_num_t pin, gpio_isr_t handler, void *arg)
{
    int rp = esp_gpio_to_rp(pin);
    if (rp < 0)
        return ESP_ERR_INVALID_ARG;
    isr_table[rp].fn = handler;
    isr_table[rp].arg = arg;
    UBaseType_t old = pin_to_core0();
    gpio_set_irq_enabled(rp, GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL, true);
    restore_affinity(old);
    return ESP_OK;
}

esp_err_t gpio_isr_handler_remove(gpio_num_t pin)
{
    int rp = esp_gpio_to_rp(pin);
    if (rp < 0)
        return ESP_ERR_INVALID_ARG;
    UBaseType_t old = pin_to_core0();
    gpio_set_irq_enabled(rp, GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL, false);
    restore_affinity(old);
    isr_table[rp].fn = NULL;
    return ESP_OK;
}

esp_err_t gpio_set_drive_capability(gpio_num_t pin, gpio_drive_cap_t cap)
{
    int rp = esp_gpio_to_rp(pin);
    if (rp < 0)
        return ESP_ERR_INVALID_ARG;
    static const enum gpio_drive_strength s[] = { GPIO_DRIVE_STRENGTH_2MA, GPIO_DRIVE_STRENGTH_4MA,
                                                  GPIO_DRIVE_STRENGTH_8MA, GPIO_DRIVE_STRENGTH_12MA };
    gpio_set_drive_strength(rp, s[cap & 3]);
    return ESP_OK;
}
