/* USB mass storage backed by the SD card ("USB drive" mode). */
#include "tusb_msc_storage.h"
#include "tusb.h"
#include "ff.h"
#include "sd_card.h"

static sd_card_t *msc_card;
static bool msc_ejected;

esp_err_t tinyusb_msc_storage_init_sdmmc(const tinyusb_msc_sdmmc_config_t *config)
{
    msc_card = config->card;
    return msc_card ? ESP_OK : ESP_ERR_INVALID_ARG;
}

esp_err_t tinyusb_msc_storage_mount(const char *base_path)
{
    (void)base_path;
    /* Hand the card to the host: the firmware stops using FatFs until reboot. */
    f_unmount("0:");
    msc_ejected = false;
    return ESP_OK;
}

void tud_msc_inquiry_cb(uint8_t lun, uint8_t vendor_id[8], uint8_t product_id[16], uint8_t product_rev[4])
{
    (void)lun;
    memcpy(vendor_id, "duckyPad", 8);
    memcpy(product_id, "duckyPad Pro SD ", 16);
    memcpy(product_rev, "1.0 ", 4);
}

bool tud_msc_test_unit_ready_cb(uint8_t lun)
{
    (void)lun;
    if (!msc_card || msc_ejected) {
        tud_msc_set_sense(lun, SCSI_SENSE_NOT_READY, 0x3a, 0x00);
        return false;
    }
    return true;
}

void tud_msc_capacity_cb(uint8_t lun, uint32_t *block_count, uint16_t *block_size)
{
    (void)lun;
    *block_count = msc_card ? msc_card->get_num_sectors(msc_card) : 0;
    *block_size = 512;
}

bool tud_msc_start_stop_cb(uint8_t lun, uint8_t power_condition, bool start, bool load_eject)
{
    (void)lun; (void)power_condition;
    if (load_eject && !start) {
        if (msc_card)
            msc_card->sync(msc_card);
        msc_ejected = true;
    }
    return true;
}

int32_t tud_msc_read10_cb(uint8_t lun, uint32_t lba, uint32_t offset, void *buffer, uint32_t bufsize)
{
    (void)lun;
    if (!msc_card || offset != 0 || bufsize % 512)
        return -1;
    if (msc_card->read_blocks(msc_card, buffer, lba, bufsize / 512) != SD_BLOCK_DEVICE_ERROR_NONE)
        return -1;
    return (int32_t)bufsize;
}

bool tud_msc_is_writable_cb(uint8_t lun)
{
    (void)lun;
    return true;
}

int32_t tud_msc_write10_cb(uint8_t lun, uint32_t lba, uint32_t offset, uint8_t *buffer, uint32_t bufsize)
{
    (void)lun;
    if (!msc_card || offset != 0 || bufsize % 512)
        return -1;
    if (msc_card->write_blocks(msc_card, buffer, lba, bufsize / 512) != SD_BLOCK_DEVICE_ERROR_NONE)
        return -1;
    return (int32_t)bufsize;
}

int32_t tud_msc_scsi_cb(uint8_t lun, uint8_t const scsi_cmd[16], void *buffer, uint16_t bufsize)
{
    (void)buffer; (void)bufsize;
    switch (scsi_cmd[0]) {
    case SCSI_CMD_PREVENT_ALLOW_MEDIUM_REMOVAL:
        return 0;
    default:
        tud_msc_set_sense(lun, SCSI_SENSE_ILLEGAL_REQUEST, 0x20, 0x00);
        return -1;
    }
}

void tud_msc_write10_complete_cb(uint8_t lun)
{
    (void)lun;
}
