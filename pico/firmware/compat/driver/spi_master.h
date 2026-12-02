/* ESP-IDF spi_master shim: the OLED shares SPI0 with the SD card (see port/hw_config.c). */
#pragma once
#include "esp_compat.h"

typedef enum { SPI1_HOST = 0, SPI2_HOST = 1, SPI3_HOST = 2 } spi_host_device_t;
#define SPI_DMA_CH_AUTO 3

typedef struct {
    int mosi_io_num, miso_io_num, sclk_io_num, quadwp_io_num, quadhd_io_num;
    int max_transfer_sz;
} spi_bus_config_t;

typedef struct {
    int clock_speed_hz;
    int mode;
    int spics_io_num;
    int queue_size;
} spi_device_interface_config_t;

typedef struct {
    size_t length;          /* in bits */
    const void *tx_buffer;
    void *rx_buffer;
} spi_transaction_t;

typedef struct spi_compat_dev *spi_device_handle_t;

esp_err_t spi_bus_initialize(spi_host_device_t host, const spi_bus_config_t *cfg, int dma_chan);
esp_err_t spi_bus_add_device(spi_host_device_t host, const spi_device_interface_config_t *cfg, spi_device_handle_t *handle);
esp_err_t spi_device_acquire_bus(spi_device_handle_t dev, TickType_t wait);
void spi_device_release_bus(spi_device_handle_t dev);
esp_err_t spi_device_polling_transmit(spi_device_handle_t dev, spi_transaction_t *trans);
