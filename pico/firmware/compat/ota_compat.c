/*
 * esp_ota_* on the RP2350 bootrom's A/B partitions.
 *
 * The flash carries a partition table with two linked partitions (A and B,
 * see partition_table.json). Firmware updates from the SD card are written
 * into the partition that is not running, then the chip reboots with a
 * "flash update" boot so the bootrom tries the new image. The new image
 * confirms itself with rom_explicit_buy() (esp_ota_mark_app_valid_cancel_rollback),
 * otherwise the bootrom falls back to the old one on the next reset, which
 * is the same try-before-you-buy behaviour as ESP-IDF's rollback.
 */
#include <stdlib.h>
#include "esp_ota_ops.h"
#include "pico/bootrom.h"
#include "pico/flash.h"
#include "hardware/flash.h"
#include "boot/picobin.h"
#include "boot/picoboot_constants.h"

static uint8_t __attribute__((aligned(4))) workarea[4 * 1024];
static esp_partition_t update_part;
static uint32_t write_pos;
static uint8_t sector_buf[FLASH_SECTOR_SIZE];
static uint32_t sector_fill;
static bool update_pending;

static int partition_location(int part, uint32_t *start, uint32_t *size)
{
    uint32_t buf[3];
    int rc = rom_get_partition_table_info(buf, 3, PT_INFO_PARTITION_LOCATION_AND_FLAGS |
                                          PT_INFO_SINGLE_PARTITION | ((uint32_t)part << 24));
    if (rc != 3)
        return -1;
    uint32_t loc = buf[1];
    uint32_t first = (loc & PICOBIN_PARTITION_LOCATION_FIRST_SECTOR_BITS) >> PICOBIN_PARTITION_LOCATION_FIRST_SECTOR_LSB;
    uint32_t last = (loc & PICOBIN_PARTITION_LOCATION_LAST_SECTOR_BITS) >> PICOBIN_PARTITION_LOCATION_LAST_SECTOR_LSB;
    *start = first * FLASH_SECTOR_SIZE;
    *size = (last - first + 1) * FLASH_SECTOR_SIZE;
    return 0;
}

const esp_partition_t *esp_ota_get_next_update_partition(const esp_partition_t *start_from)
{
    (void)start_from;
    if (rom_load_partition_table(workarea, sizeof(workarea), false) != 0)
        return NULL;
    boot_info_t bi;
    if (!rom_get_boot_info(&bi) || bi.partition < 0)
        return NULL;            /* no partition table: device was flashed without one */
    int running = bi.partition;
    int a = running;
    int b = rom_get_b_partition(running);
    int target;
    if (b >= 0) {
        target = b;             /* running from A */
    } else {
        target = -1;            /* running from B: find its A */
        for (int i = 0; i < 16; i++) {
            if (rom_get_b_partition(i) == running) { target = i; break; }
        }
        a = target;
    }
    (void)a;
    if (target < 0 || partition_location(target, &update_part.address, &update_part.size) != 0)
        return NULL;
    update_part.label = (target == running) ? "self" : "other";
    return &update_part;
}

esp_err_t esp_ota_begin(const esp_partition_t *p, size_t image_size, esp_ota_handle_t *out)
{
    if (!p)
        return ESP_ERR_NOT_FOUND;
    if (image_size != OTA_SIZE_UNKNOWN && image_size > p->size)
        return ESP_ERR_INVALID_ARG;
    write_pos = 0;
    sector_fill = 0;
    *out = 1;
    return ESP_OK;
}

struct flash_job { uint32_t offset; const uint8_t *data; };

static void erase_and_program(void *param)
{
    struct flash_job *j = param;
    flash_range_erase(j->offset, FLASH_SECTOR_SIZE);
    flash_range_program(j->offset, j->data, FLASH_SECTOR_SIZE);
}

static esp_err_t flush_sector(void)
{
    if (sector_fill == 0)
        return ESP_OK;
    if (write_pos + FLASH_SECTOR_SIZE > update_part.size)
        return ESP_ERR_INVALID_ARG;
    memset(sector_buf + sector_fill, 0xff, FLASH_SECTOR_SIZE - sector_fill);
    struct flash_job j = { update_part.address + write_pos, sector_buf };
    if (flash_safe_execute(erase_and_program, &j, 1000) != PICO_OK)
        return ESP_FAIL;
    write_pos += FLASH_SECTOR_SIZE;
    sector_fill = 0;
    return ESP_OK;
}

esp_err_t esp_ota_write(esp_ota_handle_t h, const void *data, size_t size)
{
    (void)h;
    const uint8_t *p = data;
    while (size) {
        uint32_t n = FLASH_SECTOR_SIZE - sector_fill;
        if (n > size) n = size;
        memcpy(sector_buf + sector_fill, p, n);
        sector_fill += n;
        p += n;
        size -= n;
        if (sector_fill == FLASH_SECTOR_SIZE) {
            esp_err_t e = flush_sector();
            if (e != ESP_OK)
                return e;
        }
    }
    return ESP_OK;
}

esp_err_t esp_ota_end(esp_ota_handle_t h)
{
    (void)h;
    return flush_sector();
}

esp_err_t esp_ota_set_boot_partition(const esp_partition_t *p)
{
    if (!p)
        return ESP_ERR_INVALID_ARG;
    update_pending = true;      /* acted on by the next esp_restart() */
    return ESP_OK;
}

esp_err_t esp_ota_mark_app_valid_cancel_rollback(void)
{
    /* Only meaningful right after a flash-update boot of a TBYB image; harmless otherwise. */
    rom_explicit_buy(workarea, sizeof(workarea));
    return ESP_OK;
}

/* Called by esp_restart(): boot the freshly written partition if there is one. */
bool dp_ota_reboot_if_pending(void)
{
    if (!update_pending)
        return false;
    rom_reboot(REBOOT2_FLAG_REBOOT_TYPE_FLASH_UPDATE, 10, XIP_BASE + update_part.address, 0);
    return true;
}
