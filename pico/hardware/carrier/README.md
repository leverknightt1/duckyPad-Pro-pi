# Pico 2 W carrier board (prototype), schematic

KiCad 7 project (it opens in KiCad 8 and 9 too). `duckypad_pico_carrier.pdf` is a
rendered copy.

| Sheet | Contents |
|---|---|
| MCU, power and AUX port | Pico 2 W module, reset button, AMS1117 LED rail, AUX USB-C (expansion UART), buzzer |
| Key matrix and RGB LEDs | 20 MX switches with diodes (active-low), 20 WS2812B in the original chain order |
| OLED, SD card, encoders and aux buttons | OLED FPC and its 12 V TPS61040 boost, micro-SD on SPI, two EC12E encoders, +/- buttons, matrix row 5 |

The schematic is generated from `../tools/gen_carrier.py`. To change it, edit
that script and run `python3 ../tools/gen_carrier.py`, rather than editing the
`.kicad_sch` files. Every pin connects through a named global label, so the
netlist is exact even though nothing is wired point-to-point.

Checking:

```
kicad-cli sch export netlist -o /tmp/carrier.net duckypad_pico_carrier.kicad_sch
python3 ../tools/check_netlist.py /tmp/carrier.net
```

That catches single-pin nets, undriven power nets and conflicting drivers,
and prints the Pico pin assignment. KiCad 7's command-line tool has no ERC,
so run **Inspect > Electrical Rules Checker** once in the GUI.

## Still to do before layout

- **OLED FPC footprint:** J2 has no footprint yet. Port
  `OLED_LUL_UG-2864HSWEG01_1.3_WRAPAROUND` from `pcb/duckypad.sch` /
  `pcb/old/duckypad.lbr`. The pin order in the schematic already matches it.
- **Key switch footprint:** the schematic uses `SW_Cherry_MX_1.00u_PCB`. The
  original uses Kailh hot-swap sockets, so swap the footprint if you want those.
- **Boost diode:** D3 is a Schottky (MBR0530), as the TPS61040 datasheet
  recommends. The original board used a 1N4148 there.
- **Encoder pull-ups:** the 10k pull-ups on the encoder pins are new. The
  original relied on the ESP32's internal pull-ups.
