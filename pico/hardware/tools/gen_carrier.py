#!/usr/bin/env python3
"""Generate the KiCad 7 project for the duckyPad Pro Pico 2 W carrier board.

Usage: python3 gen_carrier.py [output_dir]
Default output: ../carrier (relative to this script).

The netlist follows pico/docs/pinmap.md. Edit this script and re-run rather
than hand-editing the generated .kicad_sch files.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kisch import Library, Sheet, uid  # noqa: E402
from sexpr import Sym, dump  # noqa: E402

PROJECT = 'duckypad_pico_carrier'
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, '..', 'carrier'))

FP_R = 'Resistor_SMD:R_0805_2012Metric'
FP_C = 'Capacitor_SMD:C_0805_2012Metric'
FP_C1210 = 'Capacitor_SMD:C_1210_3225Metric'
FP_D = 'Diode_SMD:D_SOD-123'
FP_KEY = 'Button_Switch_Keyboard:SW_Cherry_MX_1.00u_PCB'
FP_LED = 'LED_SMD:LED_WS2812B_PLCC4_5.0x5.0mm_P3.2mm'
FP_TACT = 'Button_Switch_SMD:SW_SPST_EVQQ2'
FP_ENC = 'Rotary_Encoder:RotaryEncoder_Alps_EC12E-Switch_Vertical_H20mm'

# --------------------------------------------------------------------------
# Project symbol + footprint library
# --------------------------------------------------------------------------
PICO_PINS = {
    1: ('GP0', 'bidirectional'), 2: ('GP1', 'bidirectional'), 3: ('GND', 'power_in'),
    4: ('GP2', 'bidirectional'), 5: ('GP3', 'bidirectional'), 6: ('GP4', 'bidirectional'),
    7: ('GP5', 'bidirectional'), 8: ('GND', 'power_in'), 9: ('GP6', 'bidirectional'),
    10: ('GP7', 'bidirectional'), 11: ('GP8', 'bidirectional'), 12: ('GP9', 'bidirectional'),
    13: ('GND', 'power_in'), 14: ('GP10', 'bidirectional'), 15: ('GP11', 'bidirectional'),
    16: ('GP12', 'bidirectional'), 17: ('GP13', 'bidirectional'), 18: ('GND', 'power_in'),
    19: ('GP14', 'bidirectional'), 20: ('GP15', 'bidirectional'), 21: ('GP16', 'bidirectional'),
    22: ('GP17', 'bidirectional'), 23: ('GND', 'power_in'), 24: ('GP18', 'bidirectional'),
    25: ('GP19', 'bidirectional'), 26: ('GP20', 'bidirectional'), 27: ('GP21', 'bidirectional'),
    28: ('GND', 'power_in'), 29: ('GP22', 'bidirectional'), 30: ('RUN', 'input'),
    31: ('GP26', 'bidirectional'), 32: ('GP27', 'bidirectional'), 33: ('GND', 'power_in'),
    34: ('GP28', 'bidirectional'), 35: ('ADC_VREF', 'passive'), 36: ('3V3', 'power_out'),
    37: ('3V3_EN', 'input'), 38: ('GND', 'power_in'), 39: ('VSYS', 'passive'),
    40: ('VBUS', 'power_out'),
}


def _txt(size=1.27, justify=None, hide=False):
    e = [Sym('effects'), [Sym('font'), [Sym('size'), size, size]]]
    if justify:
        e.append([Sym('justify'), Sym(justify)])
    if hide:
        e.append(Sym('hide'))
    return e


def _p(name, val, x, y, hide=False):
    return [Sym('property'), name, val, [Sym('at'), x, y, 0], _txt(hide=hide)]


def pico_symbol():
    body = [Sym('symbol'), 'Pico2W_0_1',
            [Sym('rectangle'), [Sym('start'), -17.78, 26.67], [Sym('end'), 17.78, -26.67],
             [Sym('stroke'), [Sym('width'), 0.254], [Sym('type'), Sym('default')]],
             [Sym('fill'), [Sym('type'), Sym('background')]]]]
    pins = [Sym('symbol'), 'Pico2W_1_1']
    for n, (name, typ) in PICO_PINS.items():
        if n <= 20:
            x, y, ang = -20.32, 24.13 - (n - 1) * 2.54, 0
        else:
            x, y, ang = 20.32, 24.13 - (40 - n) * 2.54, 180
        pins.append([Sym('pin'), Sym(typ), Sym('line'), [Sym('at'), x, y, ang], [Sym('length'), 2.54],
                     [Sym('name'), name, _txt()], [Sym('number'), str(n), _txt()]])
    return [Sym('symbol'), 'Pico2W', [Sym('in_bom'), Sym('yes')], [Sym('on_board'), Sym('yes')],
            _p('Reference', 'U', 0, 29.21), _p('Value', 'Pico2W', 0, -29.21),
            _p('Footprint', 'duckypad_pico:RPi_Pico2W_Socket', 0, -31.75, hide=True),
            _p('Datasheet', 'https://datasheets.raspberrypi.com/picow/pico-2-w-datasheet.pdf', 0, -34.29, hide=True),
            _p('Description', 'Raspberry Pi Pico 2 W (RP2350A + CYW43439) module, 40-pin', 0, -36.83, hide=True),
            body, pins]


def led_power_symbol():
    net = '+3V3_LED'
    return [Sym('symbol'), net, [Sym('power')], [Sym('pin_names'), [Sym('offset'), 0]],
            [Sym('in_bom'), Sym('yes')], [Sym('on_board'), Sym('yes')],
            _p('Reference', '#PWR', 0, -3.81, hide=True), _p('Value', net, 0, 3.556),
            _p('Footprint', '', 0, 0, hide=True), _p('Datasheet', '', 0, 0, hide=True),
            [Sym('symbol'), net + '_0_1',
             [Sym('polyline'), [Sym('pts'), [Sym('xy'), -0.762, 1.27], [Sym('xy'), 0, 2.54]],
              [Sym('stroke'), [Sym('width'), 0], [Sym('type'), Sym('default')]], [Sym('fill'), [Sym('type'), Sym('none')]]],
             [Sym('polyline'), [Sym('pts'), [Sym('xy'), 0, 0], [Sym('xy'), 0, 2.54]],
              [Sym('stroke'), [Sym('width'), 0], [Sym('type'), Sym('default')]], [Sym('fill'), [Sym('type'), Sym('none')]]],
             [Sym('polyline'), [Sym('pts'), [Sym('xy'), 0, 2.54], [Sym('xy'), 0.762, 1.27]],
              [Sym('stroke'), [Sym('width'), 0], [Sym('type'), Sym('default')]], [Sym('fill'), [Sym('type'), Sym('none')]]]],
            [Sym('symbol'), net + '_1_1',
             [Sym('pin'), Sym('power_in'), Sym('line'), [Sym('at'), 0, 0, 90], [Sym('length'), 0], Sym('hide'),
              [Sym('name'), net, _txt()], [Sym('number'), '1', _txt()]]]]


def pico_footprint():
    """Two 1x20 rows, 17.78 mm apart: fits female headers or the castellated module."""
    fp = [Sym('footprint'), 'RPi_Pico2W_Socket', [Sym('version'), 20221018], [Sym('generator'), Sym('pcbnew')],
          [Sym('layer'), 'F.Cu'],
          [Sym('descr'), 'Raspberry Pi Pico / Pico 2 W on 2x 1x20 2.54 mm headers, 17.78 mm row spacing'],
          [Sym('attr'), Sym('through_hole')],
          [Sym('fp_text'), Sym('reference'), 'REF**', [Sym('at'), 0, -27], [Sym('layer'), 'F.SilkS'],
           _txt(1.0)],
          [Sym('fp_text'), Sym('value'), 'RPi_Pico2W_Socket', [Sym('at'), 0, 27], [Sym('layer'), 'F.Fab'],
           _txt(1.0)],
          [Sym('fp_rect'), [Sym('start'), -10.5, -25.5], [Sym('end'), 10.5, 25.5],
           [Sym('stroke'), [Sym('width'), 0.12], [Sym('type'), Sym('solid')]], [Sym('fill'), Sym('none')],
           [Sym('layer'), 'F.SilkS']],
          [Sym('fp_rect'), [Sym('start'), -10.5, -25.5], [Sym('end'), 10.5, 25.5],
           [Sym('stroke'), [Sym('width'), 0.05], [Sym('type'), Sym('solid')]], [Sym('fill'), Sym('none')],
           [Sym('layer'), 'F.CrtYd']]]
    for n in range(1, 41):
        if n <= 20:
            x, y = -8.89, -24.13 + (n - 1) * 2.54
        else:
            x, y = 8.89, 24.13 - (n - 21) * 2.54
        shape = 'rect' if n == 1 else 'oval'
        fp.append([Sym('pad'), str(n), Sym('thru_hole'), Sym(shape), [Sym('at'), x, y],
                   [Sym('size'), 1.7, 1.7], [Sym('drill'), 1.02], [Sym('layers'), '*.Cu', '*.Mask']])
    return fp


def write_project_libs():
    lib = [Sym('kicad_symbol_lib'), [Sym('version'), 20220914], [Sym('generator'), Sym('kicad_symbol_editor')],
           pico_symbol(), led_power_symbol()]
    with open(os.path.join(OUT, 'duckypad_pico.kicad_sym'), 'w') as f:
        f.write(dump(lib) + '\n')
    os.makedirs(os.path.join(OUT, 'duckypad_pico.pretty'), exist_ok=True)
    with open(os.path.join(OUT, 'duckypad_pico.pretty', 'RPi_Pico2W_Socket.kicad_mod'), 'w') as f:
        f.write(dump(pico_footprint()) + '\n')
    with open(os.path.join(OUT, 'sym-lib-table'), 'w') as f:
        f.write('(sym_lib_table\n  (lib (name "duckypad_pico")(type "KiCad")'
                '(uri "${KIPRJMOD}/duckypad_pico.kicad_sym")(options "")(descr "duckyPad Pico carrier"))\n)\n')
    with open(os.path.join(OUT, 'fp-lib-table'), 'w') as f:
        f.write('(fp_lib_table\n  (lib (name "duckypad_pico")(type "KiCad")'
                '(uri "${KIPRJMOD}/duckypad_pico.pretty")(options "")(descr "duckyPad Pico carrier"))\n)\n')


# --------------------------------------------------------------------------
# Small helpers for passives
# --------------------------------------------------------------------------
class Board:
    def __init__(self, sheet):
        self.s = sheet

    def r(self, ref, val, x, y, a, b, fp=FP_R):
        self.s.place('Device:R', ref, val, fp, x, y, {'1': a, '2': b})

    def c(self, ref, val, x, y, a, b='GND', fp=FP_C):
        self.s.place('Device:C', ref, val, fp, x, y, {'1': a, '2': b})

    def d(self, ref, x, y, anode, cathode, part='Diode:1N4148W', val='1N4148W', fp=FP_D):
        self.s.place(part, ref, val, fp, x, y, {'A': anode, 'K': cathode})


# --------------------------------------------------------------------------
# Sheets
# --------------------------------------------------------------------------
LIB = Library({'duckypad_pico': None})
ROOT_UUID = uid(PROJECT, 'root')
SHEETS = [('mcu_power', 'MCU, power and AUX port'),
          ('keys_leds', 'Key matrix and RGB LEDs'),
          ('peripherals', 'OLED, SD card, encoders and aux buttons')]
SHEET_UUID = {name: uid(PROJECT, 'sheet', name) for name, _ in SHEETS}


def new_sheet(name, title, no):
    s = Sheet(LIB, PROJECT, title, f'/{ROOT_UUID}/{SHEET_UUID[name]}')
    s.sheet_no = no
    return s


def sheet_mcu():
    s = new_sheet('mcu_power', 'MCU, power and AUX port', 1)
    b = Board(s)
    s.text('Raspberry Pi Pico 2 W module (see pico/docs/pinmap.md)', 60, 40)
    gp = {
        'GP0': 'EXP_TX', 'GP1': 'EXP_RX', 'GP2': 'SPI_SCK', 'GP3': 'SPI_MOSI', 'GP4': 'SPI_MISO',
        'GP5': 'SD_CS', 'GP6': 'OLED_CS', 'GP7': 'OLED_DC', 'GP8': 'OLED_RST', 'GP9': 'SD_DET',
        'GP10': 'ENC1_A', 'GP11': 'ENC1_B', 'GP12': 'ENC2_A', 'GP13': 'ENC2_B', 'GP14': 'LED_DIN',
        'GP15': 'BUZZER', 'GP16': 'COL0', 'GP17': 'COL1', 'GP18': 'COL2', 'GP19': 'COL3',
        'GP20': 'ROW0', 'GP21': 'ROW1', 'GP22': 'ROW2', 'GP26': 'ROW3', 'GP27': 'ROW4', 'GP28': 'ROW5',
    }
    conns = {}
    for n, (name, _) in PICO_PINS.items():
        if name in gp:
            conns[str(n)] = gp[name]
    for n in (3, 8, 13, 18, 23, 28, 33, 38):
        conns[str(n)] = 'GND'
    conns.update({'30': 'RUN', '35': None, '36': '+3V3', '37': None, '39': None, '40': 'VBUS'})
    s.place('duckypad_pico:Pico2W', 'U1', 'Pico 2 W', 'duckypad_pico:RPi_Pico2W_Socket', 101.6, 101.6, conns)

    s.text('Reset (replaces knob-reset jumper JP4)', 60, 152)
    s.place('Switch:SW_Push', 'SW_RST1', 'RESET', FP_TACT, 76.2, 162.56, {'1': 'RUN', '2': 'GND'})

    s.text('LED / OLED-boost / buzzer rail: VBUS -> 3.3 V (logic uses Pico 3V3 OUT)', 180, 40)
    s.place('Regulator_Linear:AMS1117-3.3', 'U2', 'AMS1117-3.3', 'Package_TO_SOT_SMD:SOT-223-3_TabPin2',
            215.9, 60.96, {'VI': 'VBUS', 'VO': '+3V3_LED', 'GND': 'GND'})
    b.c('C1', '4.7uF', 190.5, 76.2, 'VBUS')
    b.c('C2', '100uF', 241.3, 76.2, '+3V3_LED', fp=FP_C1210)
    b.c('C3', '100nF', 256.54, 76.2, '+3V3_LED')
    b.c('C4', '4.7uF', 271.78, 76.2, '+3V3')
    b.c('C5', '100nF', 287.02, 76.2, '+3V3')

    s.text('AUX USB-C: expansion UART on D+/D-, 5 V out via Schottky', 180, 104)
    s.place('Connector:USB_C_Receptacle_USB2.0_16P', 'J1', 'AUX', 'Connector_USB:USB_C_Receptacle_HRO_TYPE-C-31-M-12',
            203.2, 137.16, {'A4': 'AUX_VBUS', 'A5': 'AUX_CC1', 'B5': 'AUX_CC2', 'A6': 'EXP_TX', 'B6': 'EXP_TX',
                            'A7': 'EXP_RX', 'B7': 'EXP_RX', 'A8': None, 'B8': None, 'A1': 'GND', 'S1': 'GND'})
    b.r('R1', '5.1k', 254.0, 132.08, 'AUX_CC1', 'GND')
    b.r('R2', '5.1k', 269.24, 132.08, 'AUX_CC2', 'GND')
    b.d('D1', 254.0, 152.4, 'VBUS', 'AUX_VBUS', part='Diode:SS14', val='SS14',
        fp='Diode_SMD:D_SMA')
    b.c('C6', '4.7uF', 284.48, 152.4, 'AUX_VBUS')

    s.text('Buzzer (BZ1/Q1/D22 on the original)', 320, 40)
    s.place('Device:Buzzer', 'BZ1', 'Buzzer', 'Buzzer_Beeper:Buzzer_CUI_CPT-9019S-SMT', 345.44, 66.04,
            {'1': '+3V3_LED', '2': 'BZ_N'})
    b.d('D2', 368.3, 66.04, 'BZ_N', '+3V3_LED')
    s.place('Transistor_FET:BSS123', 'Q1', 'BSS123', 'Package_TO_SOT_SMD:SOT-23', 345.44, 93.98,
            {'G': 'BUZZER', 'D': 'BZ_N', 'S': 'GND'})
    b.r('R3', '5.1k', 327.66, 114.3, 'BUZZER', 'GND')

    s.text('Power flags', 320, 152)
    s.place('power:PWR_FLAG', '#FLG0101', 'PWR_FLAG', '', 330.2, 170.18, {'1': 'GND'})
    s.place('power:PWR_FLAG', '#FLG0102', 'PWR_FLAG', '', 350.52, 170.18, {'1': 'AUX_VBUS'})
    return s


def sheet_keys():
    s = new_sheet('keys_leds', 'Key matrix and RGB LEDs', 2)
    b = Board(s)
    s.text('Key matrix, active-low: columns driven low, rows pulled up. Diode anode on ROW, cathode toward COL.',
           20, 22)
    s.text('Reversed vs. the original (avoids RP2350 erratum E9). Row 5 (aux buttons) is on the peripherals sheet.',
           20, 27)
    for r in range(5):
        for c in range(4):
            x, y = 30.48 + c * 45.72, 45.72 + r * 50.8
            k = f'R{r + 1}C{c + 1}'
            node = f'K_{k}'
            s.place('Switch:SW_Push', f'SW_{k}', 'MX', FP_KEY, x, y, {'1': f'COL{c}', '2': node})
            b.d(f'D_{k}', x, y + 15.24, f'ROW{r}', node)

    s.text('WS2812B chain (same serpentine order as the original), 3.3 V LED rail', 215, 22)
    chain = ['R1C4', 'R1C3', 'R1C2', 'R1C1', 'R2C1', 'R2C2', 'R2C3', 'R2C4', 'R3C4', 'R3C3',
             'R3C2', 'R3C1', 'R4C1', 'R4C2', 'R4C3', 'R4C4', 'R5C4', 'R5C3', 'R5C2', 'R5C1']
    b.r('R10', '5.1k', 215.9, 50.8, 'LED_DIN', 'GND')
    for i, k in enumerate(chain):
        r, c = divmod(i, 4)
        x, y = 238.76 + c * 45.72, 45.72 + r * 50.8
        din = 'LED_DIN' if i == 0 else f'LED_D{i}'
        dout = f'LED_D{i + 1}' if i < len(chain) - 1 else None
        s.place('LED:WS2812B', f'LED_{k}', 'WS2812B', FP_LED, x, y,
                {'VDD': '+3V3_LED', 'VSS': 'GND', 'DIN': din, 'DOUT': dout})
        b.c(f'C_{k}', '100nF', x + 15.24, y + 20.32, '+3V3_LED')
    return s


def sheet_periph():
    s = new_sheet('peripherals', 'OLED, SD card, encoders and aux buttons', 3)
    b = Board(s)

    s.text('1.5in 128x128 OLED panel, 12-pin FPC (pinout of the original OLED128 footprint)', 20, 22)
    s.place('Connector_Generic_MountingPin:Conn_01x12_MountingPin', 'J2', 'OLED_128x128', '',
            50.8, 60.96,
            {'1': 'GND', '2': '+12V', '3': 'OLED_VCOMH', '4': '+3V3', '5': 'OLED_IREF', '6': 'OLED_CS',
             '7': 'OLED_RST', '8': 'OLED_DC', '9': 'SPI_SCK', '10': 'SPI_MOSI', '11': '+12V', '12': 'GND',
             'MP': 'GND'}, extra=[('Note', 'Footprint: port OLED_LUL_UG-2864HSWEG01_1.3_WRAPAROUND from pcb/duckypad.sch')])
    b.c('C10', '4.7uF', 76.2, 101.6, 'OLED_VCOMH')
    b.r('R11', '510k', 91.44, 101.6, 'OLED_IREF', 'GND')
    b.r('R12', '5.1k', 106.68, 101.6, '+3V3', 'OLED_CS')
    b.r('R13', '5.1k', 121.92, 101.6, '+3V3', 'OLED_RST')
    b.c('C11', '4.7uF', 76.2, 134.62, '+3V3')
    b.c('C12', '100nF', 91.44, 134.62, '+3V3')
    b.c('C13', '4.7uF', 106.68, 134.62, '+12V')
    b.c('C14', '100nF', 121.92, 134.62, '+12V')
    b.c('C15', '100nF', 137.16, 134.62, '+12V')

    s.text('12 V boost for OLED VCC (TPS61040, Vout = 1.233 x (1 + 510k/62k) = 11.4 V)', 20, 150)
    s.place('Regulator_Switching:TPS61040DBV', 'U3', 'TPS61040', 'Package_TO_SOT_SMD:SOT-23-5', 63.5, 177.8,
            {'VIN': '+3V3_LED', 'EN': '+3V3_LED', 'GND': 'GND', 'SW': 'BOOST_SW', 'FB': 'BOOST_FB'})
    s.place('Device:L', 'L1', '4.7uH', 'Inductor_SMD:L_Sunlord_SWPA4030S', 30.48, 203.2,
            {'1': '+3V3_LED', '2': 'BOOST_SW'})
    b.d('D3', 96.52, 165.1, 'BOOST_SW', '+12V', part='Device:D_Schottky', val='MBR0530')
    b.r('R14', '510k', 111.76, 177.8, '+12V', 'BOOST_FB')
    b.c('C16', '12pF', 127.0, 177.8, '+12V', 'BOOST_FB')
    b.r('R15', '62k', 111.76, 210.82, 'BOOST_FB', 'GND')
    b.c('C17', '4.7uF', 45.72, 203.2, '+3V3_LED')

    s.text('micro-SD in SPI mode on the shared bus (CS on GP5)', 170, 22)
    s.place('Connector:Micro_SD_Card_Det1', 'J3', 'microSD', 'Connector_Card:microSD_HC_Hirose_DM3AT-SF-PEJM5',
            210.82, 60.96,
            {'DAT2': 'SD_DAT2', 'DAT3/CD': 'SD_CS', 'CMD': 'SPI_MOSI', 'VDD': '+3V3', 'CLK': 'SPI_SCK',
             'VSS': 'GND', 'DAT0': 'SPI_MISO', 'DAT1': 'SD_DAT1', 'DET': 'SD_DET', 'SHIELD': 'GND'})
    for i, net in enumerate(['SD_CS', 'SPI_MOSI', 'SPI_MISO', 'SD_DAT1', 'SD_DAT2']):
        b.r(f'R{16 + i}', '10k', 180.34 + i * 15.24, 101.6, '+3V3', net)
    b.c('C18', '4.7uF', 256.54, 101.6, '+3V3')
    b.c('C19', '100nF', 271.78, 101.6, '+3V3')
    s.text('Card detect switch closes DET to the shield (GND); GP9 uses its internal pull-up', 170, 120)

    s.text('Rotary encoders: 10k pull-up, 5.1k + 100nF RC filter (A/B crossed exactly as the original)',
           170, 140)
    for i, (enc, a_net, b_net, col) in enumerate([('ENC1', 'ENC1_A', 'ENC1_B', 'COL0'),
                                                  ('ENC2', 'ENC2_A', 'ENC2_B', 'COL1')]):
        x0 = 185.42 + i * 104.14
        s.place('Device:RotaryEncoder_Switch', f'SW_{enc}', 'EC12E', FP_ENC, x0, 165.1,
                {'A': f'{enc}_PA', 'B': f'{enc}_PB', 'C': 'GND', 'S1': f'{enc}_SW', 'S2': col})
        # original: MCU "A" <- 5k1 <- encoder pin B, MCU "B" <- 5k1 <- encoder pin A
        b.r(f'R{21 + 4 * i}', '10k', x0 - 7.62, 190.5, '+3V3', f'{enc}_PB')
        b.r(f'R{22 + 4 * i}', '10k', x0 + 7.62, 190.5, '+3V3', f'{enc}_PA')
        b.r(f'R{23 + 4 * i}', '5.1k', x0 + 25.4, 190.5, f'{enc}_PB', a_net)
        b.r(f'R{24 + 4 * i}', '5.1k', x0 + 40.64, 190.5, f'{enc}_PA', b_net)
        b.c(f'C{20 + 2 * i}', '100nF', x0 + 25.4, 223.52, a_net)
        b.c(f'C{21 + 2 * i}', '100nF', x0 + 40.64, 223.52, b_net)
        b.d(f'D{4 + i}', x0 + 17.78, 254.0, 'ROW5', f'{enc}_SW')

    s.text('+ / - buttons (matrix row 5, columns 2 and 3)', 20, 232)
    for i, (name, col) in enumerate([('PLUS', 'COL2'), ('MINUS', 'COL3')]):
        x0 = 35.56 + i * 55.88
        s.place('Switch:SW_Push', f'SW_{name}', name.replace('PLUS', '+').replace('MINUS', '-'), FP_TACT,
                x0, 248.92, {'1': f'{name}_SW', '2': col})
        b.d(f'D{6 + i}', x0, 264.16, 'ROW5', f'{name}_SW')
    return s


def write_root():
    sheets = []
    for i, (name, title) in enumerate(SHEETS):
        x = 40 + i * 120
        sheets.append([Sym('sheet'), [Sym('at'), x, 60], [Sym('size'), 90, 40], [Sym('fields_autoplaced')],
                       [Sym('stroke'), [Sym('width'), 0.1524], [Sym('type'), Sym('solid')]],
                       [Sym('fill'), [Sym('color'), 0, 0, 0, 0.0]], [Sym('uuid'), SHEET_UUID[name]],
                       [Sym('property'), 'Sheetname', title, [Sym('at'), x, 59.3, 0],
                        _txt(justify='left')],
                       [Sym('property'), 'Sheetfile', f'{name}.kicad_sch', [Sym('at'), x, 100.6, 0],
                        _txt(justify='left')],
                       [Sym('instances'), [Sym('project'), PROJECT,
                                           [Sym('path'), f'/{ROOT_UUID}', [Sym('page'), str(i + 2)]]]]])
    root = Sheet(LIB, PROJECT, 'duckyPad Pro - Pico 2 W carrier', '/')
    root.text('duckyPad Pro on Raspberry Pi Pico 2 W - prototype carrier board', 40, 30, size=3.0)
    root.text('Pin map and design notes: pico/docs/pinmap.md', 40, 40)
    root.save(os.path.join(OUT, PROJECT + '.kicad_sch'), ROOT_UUID, sheets=sheets,
              extra=[[Sym('sheet_instances'), [Sym('path'), '/', [Sym('page'), '1']]]])


def write_pro():
    import json
    pro = {
        'meta': {'filename': PROJECT + '.kicad_pro', 'version': 1},
        'sheets': [[ROOT_UUID, '']] + [[SHEET_UUID[n], t] for n, t in SHEETS],
        'schematic': {'drawing': {}, 'legacy_lib_dir': '', 'legacy_lib_list': []},
        'boards': [], 'libraries': {'pinned_footprint_libs': [], 'pinned_symbol_libs': []},
        'text_variables': {},
    }
    with open(os.path.join(OUT, PROJECT + '.kicad_pro'), 'w') as f:
        json.dump(pro, f, indent=2)


def main():
    os.makedirs(OUT, exist_ok=True)
    write_project_libs()
    LIB.files['duckypad_pico'] = os.path.join(OUT, 'duckypad_pico.kicad_sym')
    for name, fn in [('mcu_power', sheet_mcu), ('keys_leds', sheet_keys), ('peripherals', sheet_periph)]:
        s = fn()
        s.save(os.path.join(OUT, f'{name}.kicad_sch'), SHEET_UUID[name])
    write_root()
    write_pro()
    print('wrote', OUT)


if __name__ == '__main__':
    main()
