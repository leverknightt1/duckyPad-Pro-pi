/* ESP-IDF UART shim (expansion port) */
#pragma once
#include "esp_compat.h"

typedef int uart_port_t;
typedef enum { UART_DATA_8_BITS = 3 } esp_uart_word_length_t;
typedef enum { UART_PARITY_DISABLE = 0 } esp_uart_parity_t;
typedef enum { UART_STOP_BITS_1 = 1 } esp_uart_stop_bits_t;
typedef enum { UART_HW_FLOWCTRL_DISABLE = 0 } esp_uart_hw_flowcontrol_t;
typedef enum { UART_SCLK_DEFAULT = 0 } esp_uart_sclk_t;

typedef struct {
    int baud_rate; esp_uart_word_length_t data_bits; esp_uart_parity_t parity; esp_uart_stop_bits_t stop_bits;
    esp_uart_hw_flowcontrol_t flow_ctrl; esp_uart_sclk_t source_clk;
} uart_config_t;

esp_err_t uart_driver_install(uart_port_t port, int rx_buf, int tx_buf, int queue_size, void *queue, int flags);
esp_err_t uart_param_config(uart_port_t port, const uart_config_t *cfg);
esp_err_t uart_set_pin(uart_port_t port, int tx, int rx, int rts, int cts);
int uart_write_bytes(uart_port_t port, const void *src, size_t size);
int uart_read_bytes(uart_port_t port, void *buf, uint32_t length, TickType_t ticks_to_wait);
