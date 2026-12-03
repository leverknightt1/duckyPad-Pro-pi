# duckyPad Pro firmware for RP2350 (Pico 2 W)

Port of the duckyPad Pro firmware (upstream 3.3.5) from the ESP32-S3 to the
RP2350, using the Pico SDK and FreeRTOS SMP on both Cortex-M33 cores.

## Layout

| Folder | What |
|---|---|
| `app/` | Upstream application code: duckyScript VM, profiles, OLED UI, keypress handling, HID, LEDs. Almost unchanged (see `app/README.md`). |
| `compat/` | ESP-IDF compatibility layer: GPIO (with ESP32 -> RP2350 pin translation), SPI master, LED strip (PIO), UART, LEDC/PWM, TinyUSB install, OTA (A/B partitions), and POSIX file I/O over FatFs. |
| `port/` | RP2350-specific code: `main()`, key matrix and buttons, SD card mount, USB mass storage, SD/SPI hardware config, WS2812 PIO program, Bluetooth stub. |
| `config/` | FreeRTOS, TinyUSB and FatFs configuration. |
| `include/board_pins.h` | Pin assignment, shared by the Pico 2 W carrier and the future bare-RP2350 board. |

## Build

Needs `cmake`, `ninja` (or make) and `arm-none-eabi-gcc` 13+.

```
cmake -B build -G Ninja
cmake --build build
```

This downloads the Pico SDK 2.2.0, the Raspberry Pi FreeRTOS-Kernel fork
and carlk3's no-OS-FatFS-SD-SDIO-SPI-RPi-Pico at pinned versions. To use
local copies instead, set `PICO_SDK_PATH`, `FREERTOS_KERNEL_PATH` and/or
`FATFS_SD_PATH`.

Two versions:

| Version | Configure | Output |
|---|---|---|
| 1: USB only | `cmake -B build -G Ninja` | `build/dpp_rp2350.uf2` |
| 2: USB + Bluetooth LE | `cmake -B build-bt -G Ninja -DDP_ENABLE_BT=ON` | `build-bt/dpp_rp2350_bt.uf2` |

Output: `build/dpp_rp2350.uf2` (drag onto the Pico in BOOTSEL mode) and
`build/dpp_rp2350.bin` (for SD-card updates, see below).

## Flashing

**Simple:** hold BOOTSEL, plug in USB, copy `dpp_rp2350.uf2` to the `RP2350` drive.

**With SD-card updates:** firmware updates from the SD card (upstream's
`DPP_FW_*.bin` mechanism) need the A/B partition table, flashed once:

```
picotool partition create partition_table.json pt.uf2
picotool load pt.uf2 && picotool reboot -u
picotool load -x build/dpp_rp2350.uf2
```

After that, put the `.bin` on the SD card as `DPP_FW_<version>_<crc32>.bin`
(the same naming as upstream, crc32 in lowercase hex). The firmware writes it
into the other partition and reboots into it. Configure with
`-DDP_OTA_TBYB=ON` to have the bootrom roll back an update that doesn't start.

## How it maps onto the RP2350

- **Both cores:** FreeRTOS SMP. The USB device task is pinned to core 0 next
  to the USB interrupt. Key scanning, keypress handling, the duckyScript VM
  and the UI float across both cores.
- **Key matrix:** active-low with reversed diodes, and the two encoder
  buttons and +/- sit on a sixth row (`port/input_task.c`). See
  `../docs/pinmap.md` for why.
- **Rotary encoders:** upstream's interrupt-driven state machine, on RP2350 GPIO interrupts.
- **RGB LEDs:** PIO state machine (no CPU time per bit).
- **SD card:** SPI on the bus shared with the OLED. The OLED driver takes the
  SD library's bus lock for each transfer.
- **USB:** TinyUSB, the same HID report layout and HID+MSC "USB drive" mode as upstream.
- **Clock:** the AON timer keeps time across software reboots, like the ESP32 RTC.
- **Bluetooth (version 2 only):** BLE HID over GATT on the CYW43439 with
  BTstack (`bt/`). It behaves like upstream: it advertises as "duckyPad Pro",
  pairs with LE Secure Connections and shows the 6-digit code on the OLED,
  sends keyboard, media-key and mouse reports, and receives the keyboard LED
  state. "Use BT" Never/Always/Auto works as upstream. Bonds are stored in the
  last flash sectors, and the settings menu's erase option wipes them. The
  radio and BTstack run on core 0. Version 1 uses `port/bluetooth_stub.c`.

## Status

Both versions build and link. Version 1 uses about 200 KB of flash, and
version 2 about 550 KB, including the CYW43439 firmware. Both use about
300 KB of RAM, including a 160 KB FreeRTOS heap. It has **not yet run on hardware**. The
first things to check on a Pico 2 W are the OLED, the key matrix scan, USB
enumeration and the SD mount. For version 2: pairing from a PC or phone,
typing over Bluetooth, reconnecting after a power cycle, and Auto mode
falling back to Bluetooth when there's no USB host.
