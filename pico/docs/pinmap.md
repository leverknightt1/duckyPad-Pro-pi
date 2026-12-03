# duckyPad Pro on RP2350: pin map and prototype carrier board

This is step 1 of the port: every signal the ESP32-S3 drives on the original
duckyPad Pro (rev 3, `pcb/duckypad.sch` and `firmware/dpp_fw/main`), and where
it goes on a Raspberry Pi Pico 2 W.

The same GPIO numbers are meant to carry over unchanged to the later
bare-RP2350 board, so the firmware has one pin header for both
(`pico/firmware/include/board_pins.h`).

## 1. What the original uses

| Function | ESP32-S3 GPIO | Notes |
|---|---|---|
| Key matrix COL0..COL3 | 42, 41, 39, 38 | Driven high one at a time |
| Key matrix ROW0..ROW4 | 45, 40, 37, 36, 35 | Read with pull-downs, diode cathode on the row |
| Encoder 1 A / B | 2 / 1 | External RC filter (R13/C2, R8/C1) |
| Encoder 2 A / B | 5 / 4 | External RC filter (R15/C10, R14/C9) |
| Encoder 1 push | 0 | Direct to GPIO |
| Encoder 2 push | 3 | Also jumpered to CHIP_PU via JP4 (knob reset) |
| + / - buttons | 17 / 18 | Direct to GPIO |
| SD card (SDMMC, 1-bit) CLK / CMD / D0 | 8 / 9 / 7 | 40 MHz |
| SD card detect | 6 | |
| OLED (SPI) SCK / MOSI / CS / DC / RESET | 11 / 10 / 14 / 12 / 13 | 1.5" 128x128 panel, 12 V VCC from a TPS61040 boost |
| WS2812B data (20 LEDs) | 46 | LEDs run from 3.3 V |
| Buzzer (PWM via BSS123) | 34 | 1 kHz LEDC; also on SH1 pin 8 |
| Expansion UART TX / RX | 16 / 15 | Routed to the AUX USB-C port's D+ / D- |
| USB D- / D+ | 19 / 20 | Native USB, full speed |
| SH1 "mystery" header | 21, 33, 47, 48, U0TXD, U0RXD | Not used by firmware 3.3.5 |

That's 31 GPIOs, not counting USB or the SH1 header. The Pico 2 W exposes
26 (GP0 to GP22 and GP26 to GP28). GP23, 24, 25 and 29 belong to the
wireless chip.

## 2. How it fits into 26 pins

Three changes, none of which drops a feature:

1. **OLED and SD share one SPI bus** (saves 2 pins). The SD card moves from
   SDMMC to SPI mode. USB on the RP2350 is full speed (12 Mbit/s), the same
   as the ESP32-S3, so SPI at 25 to 31 MHz still keeps up with USB drive mode.
   The firmware guards the bus with a mutex, and the OLED uses a separate CS.
2. **The four extra buttons join the key matrix as a sixth row** (saves 3
   pins). These are encoder 1 push, encoder 2 push, + and -. Each gets a
   diode like the main keys.
3. **The matrix is inverted to active-low** (no pin change, but it matters).
   Columns are driven low, and rows use pull-ups. This avoids RP2350
   erratum E9, where internal pull-downs can latch on the A2 stepping
   used on many Pico 2 boards. **All matrix diodes are reversed** compared
   to the original: anode on the row, cathode on the column.

That brings the total to exactly 26. If a spare pin is needed later, OLED
RESET (GP8) can be replaced with an RC reset on the panel.

## 3. Pico 2 W pin assignment

| GPIO | Pico pin | Function | Peripheral | Original ESP32 GPIO |
|---|---|---|---|---|
| GP0 | 1 | Expansion UART TX, to AUX D+ | UART0 TX | 16 |
| GP1 | 2 | Expansion UART RX, from AUX D- | UART0 RX | 15 |
| GP2 | 4 | SPI SCK (OLED + SD) | SPI0 SCK | 11 / 8 |
| GP3 | 5 | SPI MOSI (OLED + SD) | SPI0 TX | 10 / 9 |
| GP4 | 6 | SPI MISO (SD only) | SPI0 RX | 7 |
| GP5 | 7 | SD CS | GPIO | - |
| GP6 | 9 | OLED CS | GPIO | 14 |
| GP7 | 10 | OLED DC | GPIO | 12 |
| GP8 | 11 | OLED RESET | GPIO | 13 |
| GP9 | 12 | SD card detect | GPIO, pull-up | 6 |
| GP10 | 14 | Encoder 1 A | PIO quadrature | 2 |
| GP11 | 15 | Encoder 1 B | PIO quadrature | 1 |
| GP12 | 16 | Encoder 2 A | PIO quadrature | 5 |
| GP13 | 17 | Encoder 2 B | PIO quadrature | 4 |
| GP14 | 19 | WS2812B data | PIO | 46 |
| GP15 | 20 | Buzzer, to BSS123 gate | PWM7 B | 34 |
| GP16 | 21 | Matrix COL0 | GPIO out | 42 |
| GP17 | 22 | Matrix COL1 | GPIO out | 41 |
| GP18 | 24 | Matrix COL2 | GPIO out | 39 |
| GP19 | 25 | Matrix COL3 | GPIO out | 38 |
| GP20 | 26 | Matrix ROW0 | GPIO in, pull-up | 45 |
| GP21 | 27 | Matrix ROW1 | GPIO in, pull-up | 40 |
| GP22 | 29 | Matrix ROW2 | GPIO in, pull-up | 37 |
| GP26 | 31 | Matrix ROW3 | GPIO in, pull-up | 36 |
| GP27 | 32 | Matrix ROW4 | GPIO in, pull-up | 35 |
| GP28 | 34 | Matrix ROW5 (aux buttons) | GPIO in, pull-up | 0, 3, 17, 18 |

Row 5 holds encoder 1 push on COL0, encoder 2 push on COL1, + on COL2 and
- on COL3.

Pin choices that matter:

- **Encoder A/B pairs are adjacent** (GP10/11, GP12/13), so one PIO
  quadrature program per encoder can read them with no CPU load.
- **Columns are contiguous** (GP16 to GP19), so one masked write selects a
  column. Rows are read with a single `gpio_get_all()`.
- **GP0/GP1 are the default stdio UART** in the Pico SDK. The firmware turns
  stdio UART off and uses USB CDC or SWD for debug output.
- **SWD** uses the Pico's own debug header, not GPIO.
- **Wireless:** GP23, 24, 25 and 29 stay reserved on the bare-chip board, so
  a CYW43439 can be added later with the same wiring as the Pico 2 W.

## 4. Prototype carrier board

The carrier is the original duckyPad Pro layout with the ESP32 area replaced
by two 1x20 female headers for the Pico 2 W (or a castellated footprint).

**Kept from the original, unchanged:** 20 MX switches with WS2812B under each,
both rotary encoders with their RC filters, + / - buttons, the 1.5" 128x128
OLED with its TPS61040 12 V boost (U19, L2, D1, R7, R10, C35), the micro-SD
holder (SD1), the buzzer (BZ1, Q1, D22, R19) and the AUX USB-C port (U1)
with its CC resistors.

**Changed:**

- **Matrix diodes reversed** and four more switch diodes added for row 5
  (section 2).
- **SD card wired for SPI:** CLK to GP2, CMD (DI) to GP3, DAT0 (DO) to GP4,
  DAT3 (CS) to GP5, with 10 k pull-ups on CMD, DAT0 and DAT3 and one on the
  unused DAT1/DAT2.
- **Main USB:** for the prototype, use the Pico 2 W's own micro-USB. The
  carrier's USB-C (U2) and its CC resistors can be left off. If you want the
  USB-C port anyway, wire Pico test pads TP2 (D-) and TP3 (D+) to it and
  leave the micro-USB unplugged.
- **Power:** Pico VBUS (pin 40) feeds the carrier's AMS1117 (IC2) to make a
  separate 3.3 V rail for the LEDs, the OLED boost and the buzzer. 20
  WS2812Bs at full white can draw several hundred mA, more than the Pico's
  3V3 OUT should supply. Pico 3V3 OUT (pin 36) powers only logic: the SD
  card, OLED logic and pull-ups. The grounds are shared. WS2812B data at
  3.3 V is within spec because the LEDs also run from 3.3 V.
- **AUX port power:** AUX VBUS is fed from Pico VBUS through a Schottky
  diode, so expansion modules are powered but can't back-power the Pico.
  This replaces jumpers JP1/JP2.
- **Reset:** the knob-reset jumper (JP4) can't stay, because encoder 2 push
  is now in the matrix. Add a small reset button from Pico RUN (pin 30) to
  GND. The Pico's BOOTSEL button stays reachable.
- **SH1 header:** dropped on the prototype (no spare GPIOs, and nothing in
  firmware 3.3.5 uses it).

## 5. Notes for the bare-RP2350 board (step 4)

- Use the **RP2350A** (QFN-60), the same chip as the Pico 2 W, so the pin
  map and firmware stay the same. The RP2350B (QFN-80, 48 GPIO) would give
  the OLED and SD separate buses and free up the matrix, but needs its own
  pin map.
- Copy the Pico 2 W reference design for the core: 12 MHz crystal, QSPI
  flash (16 MB recommended for A/B firmware slots), the on-chip buck
  regulator with its inductor, BOOTSEL on QSPI_SS, and RUN.
- Leave room for an optional CYW43439 on GP23/24/25/29 matching the Pico 2 W.
- The main USB-C goes straight to the RP2350's USB pins with 27 ohm series
  resistors, as in the Pico reference design.

## 6. ESP-IDF to Pico SDK mapping (for step 2)

| Original (ESP-IDF) | RP2350 replacement |
|---|---|
| FreeRTOS (dual core) | FreeRTOS-Kernel SMP, RP2350 port, tasks pinned per core |
| esp_tinyusb HID + MSC | TinyUSB in the Pico SDK, MSC backed by the SD card |
| SDMMC + FATFS VFS | FatFs over SPI (e.g. carlk3 no-OS-FatFS-SD-SDIO-SPI-RPi-Pico) |
| spi_master (OLED) | Hardware SPI0 + DMA, shared with SD under a mutex |
| led_strip (RMT) | PIO WS2812 program |
| rotary_encoder (GPIO ISR) | PIO quadrature program |
| LEDC (buzzer) | Hardware PWM |
| UART1 (expansion) | UART0 |
| esp_ota + rollback, SD firmware update | RP2350 partition table with A/B slots and try-before-you-buy |
| RTC_NOINIT_ATTR time | `__uninitialized_ram` + AON timer |
| esp_read_mac (drive label) | `pico_get_unique_board_id()` |
| bootloader_random | `get_rand_32()` (hardware TRNG) |
| esp_restart | `watchdog_reboot()` |
| esp_hid Bluetooth (BLE HID) | BTstack HOGP on the CYW43439, behind a `DP_ENABLE_BT` build flag |
