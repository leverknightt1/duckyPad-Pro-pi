# Key and knob breakout board (test board)

This board has the 20 key switches, both rotary encoders (with push) and the
PROFILE -/+ buttons. It has no microcontroller and no screen. Everything comes
out on a 16-pin ribbon header (J1). You can then wire a Pico 2 W on a breadboard
to it and run the normal firmware. The wiring matches the carrier board exactly:
the matrix is active-low, and row 5 carries the encoder pushes and the -/+
buttons. No firmware changes are needed.

![front](preview_front.png)

- **Size:** 96 x 156 mm, 2 layers. The board is routed, and KiCad DRC reports
  0 errors and 0 unconnected pads.
- **Parts:** all through-hole, so it is easy to hand-solder.
- **Design files:** schematic `duckypad_pico_breakout_schematic.pdf`, layout
  `duckypad_pico_breakout_pcb.pdf`.
- **For the fab:**
  - `fab/duckypad_pico_breakout_gerbers.zip`: upload as-is to JLCPCB or PCBWay.
  - `fab/duckypad_pico_breakout_bom.csv`: parts list.

## Ribbon header to Pico 2 W

J1 is a standard 2x8 IDC header with 2.54 mm pitch. You can fit a shrouded box
header and use a 16-way ribbon with a breadboard adapter. You can also fit plain
pins and use 16 jumper wires.

| J1 | Signal | Pico 2 W pin | J1 | Signal | Pico 2 W pin |
|---|---|---|---|---|---|
| 1 | +3V3 | 3V3(OUT), pin 36 | 2 | GND | GND, e.g. pin 38 |
| 3 | COL0 | GP16, pin 21 | 4 | COL1 | GP17, pin 22 |
| 5 | COL2 | GP18, pin 24 | 6 | COL3 | GP19, pin 25 |
| 7 | ROW0 | GP20, pin 26 | 8 | ROW1 | GP21, pin 27 |
| 9 | ROW2 | GP22, pin 29 | 10 | ROW3 | GP26, pin 31 |
| 11 | ROW4 | GP27, pin 32 | 12 | ROW5 | GP28, pin 34 |
| 13 | ENC1_A | GP10, pin 14 | 14 | ENC1_B | GP11, pin 15 |
| 15 | ENC2_A | GP12, pin 16 | 16 | ENC2_B | GP13, pin 17 |

The same table is printed on the board next to J1. The rows need no external
pull-ups, because the firmware enables the Pico's internal ones. The only thing
+3V3 feeds is the four encoder pull-ups.

### What the firmware will do without the rest of the hardware

- **Missing parts:** the OLED, SD card, LEDs and buzzer are not on this board.
  The firmware still runs. You can also wire those to the breadboard Pico using
  the pins in `pico/docs/pinmap.md`.
- **Without an SD card:** the firmware stops at the "no SD card" screen, as the
  original does. Profiles live on the card, so a micro-SD breakout on SPI0
  (GP2-5, card detect on GP9) is worth adding to the breadboard to test real
  key presses.

## Parts

| Qty | Part |
|---|---|
| 20 | MX-style key switches (3-pin or 5-pin) |
| 24 | 1N4148 diodes, DO-35 |
| 4 | 10k resistors (1/4 W) |
| 4 | 5.1k resistors (1/4 W) |
| 4 | 100 nF ceramic capacitors, 2.5 mm pitch |
| 2 | Rotary encoders with push switch, 12 mm (Alps EC12E, Bourns PEC12R or EC11) |
| 2 | 6x6 mm tactile switches |
| 1 | 2x8 box header (or 2x8 pin header) |
| 4 | M3 standoffs (optional) |

Diode direction: the key diodes have their cathode (band) next to the "K" mark,
on the switch side. The anode goes to the row. This is the reverse of the
original duckyPad, as on the carrier.

## Regenerating

Everything here comes from `../tools/gen_breakout.py`. That script builds the
schematic, places the parts, and routes the board with `../tools/gridroute.py`
(a small 2-layer grid router). It then writes the PDFs, Gerbers and BOM. It
needs KiCad 7 or later (`kicad-cli` and the `pcbnew` Python module).

```
python3 ../tools/gen_breakout.py            # about 1 minute, mostly routing
python3 ../tools/gen_breakout.py --no-route # placement only, if you want to route by hand in KiCad
```
