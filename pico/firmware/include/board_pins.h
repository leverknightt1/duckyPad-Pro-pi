// Pin assignment for duckyPad Pro on RP2350 (Pico 2 W carrier and bare-chip board).
// See pico/docs/pinmap.md for the reasoning behind each choice.
#pragma once

// Expansion UART on the AUX USB-C port (TX on D+, RX on D-)
#define DP_EXP_UART        uart0
#define DP_EXP_UART_TX     0
#define DP_EXP_UART_RX     1
#define DP_EXP_UART_BAUD   115200

// Shared SPI bus: OLED and SD card
#define DP_SPI             spi0
#define DP_SPI_SCK         2
#define DP_SPI_MOSI        3
#define DP_SPI_MISO        4   // SD only
#define DP_SD_CS           5
#define DP_OLED_CS         6
#define DP_OLED_DC         7
#define DP_OLED_RESET      8
#define DP_SD_DETECT       9   // pull-up

// Rotary encoders (A/B adjacent for PIO quadrature)
#define DP_ENC1_A          10
#define DP_ENC1_B          11
#define DP_ENC2_A          12
#define DP_ENC2_B          13

#define DP_WS2812          14
#define DP_BUZZER          15  // PWM7 B, drives BSS123 gate

// Key matrix: active-low (columns driven low, rows pulled up).
// Diodes: anode on row, cathode on column.
#define DP_MATRIX_NUM_COLS 4
#define DP_MATRIX_NUM_ROWS 6   // rows 0-4 = 20 main keys, row 5 = aux buttons
#define DP_COL0            16
#define DP_COL1            17
#define DP_COL2            18
#define DP_COL3            19
#define DP_ROW0            20
#define DP_ROW1            21
#define DP_ROW2            22
#define DP_ROW3            26
#define DP_ROW4            27
#define DP_ROW5            28

// Row 5 (aux buttons) column positions
#define DP_AUX_ROW         5
#define DP_AUX_COL_RE1     0   // encoder 1 push
#define DP_AUX_COL_RE2     1   // encoder 2 push
#define DP_AUX_COL_PLUS    2
#define DP_AUX_COL_MINUS   3

#define DP_COL_MASK ((1u << DP_COL0) | (1u << DP_COL1) | (1u << DP_COL2) | (1u << DP_COL3))
#define DP_ROW_MASK ((1u << DP_ROW0) | (1u << DP_ROW1) | (1u << DP_ROW2) | \
                     (1u << DP_ROW3) | (1u << DP_ROW4) | (1u << DP_ROW5))

// GP23, GP24, GP25, GP29 are reserved for the CYW43439 wireless chip.
