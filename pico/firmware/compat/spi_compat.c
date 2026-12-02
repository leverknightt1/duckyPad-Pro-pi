/* ESP-IDF spi_master API for the OLED, sharing SPI0 with the SD card.
 * The SD library's bus mutex is held for each OLED transfer, and the bus clock
 * is switched to the OLED's rate for the duration. */
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "hardware/spi.h"
#include "hardware/gpio.h"
#include "spi_bus.h"

struct spi_compat_dev {
    int cs_rp;
    uint32_t hz;
};

static struct spi_compat_dev oled_dev;

esp_err_t spi_bus_initialize(spi_host_device_t host, const spi_bus_config_t *cfg, int dma_chan)
{
    (void)host; (void)cfg; (void)dma_chan;
    spi_t *bus = dp_shared_spi();
    if (!bus->initialized && !my_spi_init(bus))
        return ESP_FAIL;
    return ESP_OK;
}

esp_err_t spi_bus_add_device(spi_host_device_t host, const spi_device_interface_config_t *cfg, spi_device_handle_t *handle)
{
    (void)host;
    oled_dev.cs_rp = esp_gpio_to_rp(cfg->spics_io_num);
    oled_dev.hz = cfg->clock_speed_hz;
    gpio_init(oled_dev.cs_rp);
    gpio_put(oled_dev.cs_rp, 1);
    gpio_set_dir(oled_dev.cs_rp, GPIO_OUT);
    *handle = &oled_dev;
    return ESP_OK;
}

esp_err_t spi_device_acquire_bus(spi_device_handle_t dev, TickType_t wait)
{
    (void)wait;
    spi_t *bus = dp_shared_spi();
    spi_lock(bus);
    spi_set_baudrate(bus->hw_inst, dev->hz);
    gpio_put(dev->cs_rp, 0);
    return ESP_OK;
}

void spi_device_release_bus(spi_device_handle_t dev)
{
    spi_t *bus = dp_shared_spi();
    while (spi_is_busy(bus->hw_inst))
        tight_loop_contents();
    gpio_put(dev->cs_rp, 1);
    spi_set_baudrate(bus->hw_inst, bus->baud_rate);
    spi_unlock(bus);
}

esp_err_t spi_device_polling_transmit(spi_device_handle_t dev, spi_transaction_t *t)
{
    (void)dev;
    spi_t *bus = dp_shared_spi();
    if (t->tx_buffer)
        spi_write_blocking(bus->hw_inst, t->tx_buffer, (t->length + 7) / 8);
    while (spi_is_busy(bus->hw_inst))
        tight_loop_contents();
    return ESP_OK;
}
