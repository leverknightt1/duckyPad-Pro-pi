# Key and knob breakout board (test board)

This board has the 20 key switches, both rotary encoders (with push) and the
PROFILE -/+ buttons. It has no microcontroller and no screen. Everything comes
out on a 16-pin ribbon header (J1). You can then wire a Pico 2 W on a breadboard
to it and run the normal firmware. The wiring matches the carrier board exactly:
the matrix is active-low, and row 5 carries the encoder pushes and the -/+
buttons. No firmware changes are needed.

![front](preview_front.png)

- **Board:** 96 x 156 mm, 2 layers, revision P2. Designed to be assembled by
  JLCPCB.
- **Back (SMD side):** the parts are on the back, so only one SMT side is
  needed:
  - 20 Kailh hot-swap sockets
  - 24 SOD-123 diodes
  - 0805 resistors and capacitors
- **Front (through-hole):** the encoders, the -/+ buttons and the ribbon
  header.
- **Key switches:** these are not soldered. Any MX-style switch, 3-pin or
  5-pin, pushes into the sockets.
- **Design-rule check:** KiCad DRC shows 0 errors and 0 unconnected pads.

## Ordering it assembled from JLCPCB

Files are in `fab/`:

| File | Upload it as |
|---|---|
| `duckypad_pico_breakout_gerbers.zip` | Gerber file (the board) |
| `duckypad_pico_breakout_bom_jlcpcb.csv` | BOM |
| `duckypad_pico_breakout_cpl_jlcpcb.csv` | CPL / pick-and-place |

1. Go to jlcpcb.com and choose "Order now". Upload the Gerber zip.
2. Set the board options:
   - Layers: 2
   - Quantity: 5 (or more)
   - Any color
   - Surface finish: HASL is fine
   - Thickness: 1.6 mm
3. Turn on **PCB Assembly**:
   - Choose **Standard** (needed for the through-hole parts).
   - Choose **Bottom side**, because the SMD parts are on the back.
   - Set the quantity.
4. Upload the BOM and CPL files when asked. JLCPCB matches the LCSC numbers and
   shows stock and price for each line.
5. Check these lines in the part-matching step:

   | Part | LCSC number | What to check |
   |---|---|---|
   | Encoders | C370986 | It's an Alps EC11E with a push switch. If it's out of stock, pick any EC11-footprint encoder **with switch** and a 20 mm shaft. |
   | Tact switches | C381024 | It's a 6x6 mm through-hole switch. Any 6x6 THT 4-pin switch fits, at whatever height you like. |
   | Box header | C3406 | It's a 2x8 shrouded header at 2.54 mm. |

   The hot-swap sockets (C2803348) are an extended part. The diodes, resistors
   and capacitors are JLCPCB basic parts.
6. Check the placement preview:
   - **Diodes:** the band (cathode) must sit on pad 1. In the KiCad
     footprint, pad 1 is the square side. If any diode or socket shows up
     rotated 180 degrees, rotate it in the preview tool before you confirm.
     This is common and costs nothing to fix.
   - **Hot-swap sockets:** each socket's two metal tabs must line up with the
     two square pads beside each key.

You still supply the key switches and keycaps, the ribbon cable and the Pico.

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

| Qty | Part | LCSC |
|---|---|---|
| 20 | Kailh MX hot-swap socket CPG151101S11 | C2803348 |
| 24 | 1N4148W diode, SOD-123 | C81598 |
| 4 | 10k 0805 resistor | C17414 |
| 4 | 5.1k 0805 resistor | C27834 |
| 4 | 100 nF 0805 capacitor | C49678 |
| 2 | Rotary encoder with push switch, EC11 footprint, 20 mm shaft | C370986 |
| 2 | 6x6 mm through-hole tactile switch | C381024 |
| 1 | 2x8 box header, 2.54 mm | C3406 |
| 20 | MX-style key switches (not assembled, plug in) | |
| 4 | M3 standoffs (optional) | |

## Regenerating

Everything here comes from `../tools/gen_breakout.py`. That script builds the
schematic and the hot-swap socket footprint, places the parts, and routes the
board with `../tools/gridroute.py` (a small 2-layer grid router). It then writes
the PDFs, the Gerbers and the JLCPCB BOM and CPL files. It
needs KiCad 7 or later (`kicad-cli` and the `pcbnew` Python module).

```
python3 ../tools/gen_breakout.py            # about 1 minute, mostly routing
python3 ../tools/gen_breakout.py --no-route # placement only, if you want to route by hand in KiCad
```
