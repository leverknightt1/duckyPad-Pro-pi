/* ESP-IDF UART API for the expansion port (UART0 on GP0/GP1). */
#include "driver/uart.h"
#include "driver/gpio.h"
#include "hardware/uart.h"
#include "hardware/gpio.h"
#include "board_pins.h"

static int baud = 115200;

esp_err_t uart_driver_install(uart_port_t port, int rx_buf, int tx_buf, int qs, void *q, int flags)
{
    (void)port; (void)rx_buf; (void)tx_buf; (void)qs; (void)q; (void)flags;
    return ESP_OK;
}

esp_err_t uart_param_config(uart_port_t port, const uart_config_t *cfg)
{
    (void)port;
    baud = cfg->baud_rate;
    return ESP_OK;
}

esp_err_t uart_set_pin(uart_port_t port, int tx, int rx, int rts, int cts)
{
    (void)port; (void)rts; (void)cts;
    uart_init(DP_EXP_UART, baud);
    gpio_set_function(esp_gpio_to_rp(tx), GPIO_FUNC_UART);
    gpio_set_function(esp_gpio_to_rp(rx), GPIO_FUNC_UART);
    gpio_pull_up(esp_gpio_to_rp(rx));
    return ESP_OK;
}

int uart_write_bytes(uart_port_t port, const void *src, size_t size)
{
    (void)port;
    uart_write_blocking(DP_EXP_UART, src, size);
    return (int)size;
}

int uart_read_bytes(uart_port_t port, void *buf, uint32_t length, TickType_t ticks_to_wait)
{
    (void)port;
    uint8_t *p = buf;
    uint32_t n = 0;
    TickType_t start = xTaskGetTickCount();
    while (n < length) {
        if (uart_is_readable(DP_EXP_UART)) {
            p[n++] = uart_getc(DP_EXP_UART);
            continue;
        }
        if (xTaskGetTickCount() - start >= ticks_to_wait)
            break;
        vTaskDelay(1);
    }
    return (int)n;
}
