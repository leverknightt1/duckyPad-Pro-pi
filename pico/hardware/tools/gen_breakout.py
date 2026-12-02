#!/usr/bin/env python3
"""Generate the duckyPad Pico key/knob breakout board (schematic + PCB).

A test board with no MCU and no screen: the 20 key switches, the two rotary
encoders (with push switches) and the +/- profile buttons, wired exactly like
the carrier board (active-low matrix, row 5 = aux buttons), brought out to a
2x8 IDC header. A ribbon cable and a breadboard adapter connect it to a Pico 2 W
on a breadboard, which then runs the normal firmware unchanged.

Usage:
    python3 gen_breakout.py [--no-route]

Writes ../breakout/. Tracks come from gridroute.py, a small grid autorouter.
Needs KiCad 7+ (kicad-cli and the pcbnew Python module).
"""
import argparse
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from kisch import Library, Sheet, uid  # noqa: E402
from sexpr import parse, find, find1  # noqa: E402

PROJECT = 'duckypad_pico_breakout'
OUT = os.path.abspath(os.path.join(HERE, '..', 'breakout'))
REV = 'P2'

PROJ_LIB = 'duckypad_breakout'
FP_KEY = PROJ_LIB + ':SW_MX_Hotswap_Kailh'          # Kailh hot-swap socket on the back
FP_DKEY = FP_DV = 'Diode_SMD:D_SOD-123'
FP_RV = 'Resistor_SMD:R_0805_2012Metric'
FP_C = 'Capacitor_SMD:C_0805_2012Metric'
FP_ENC = 'Rotary_Encoder:RotaryEncoder_Alps_EC11E-Switch_Vertical_H20mm'
# SMD parts all go on the back, so the factory only needs one SMT side
BOTTOM = {FP_KEY, FP_DKEY, FP_RV, FP_C}

# LCSC part numbers for JLCPCB assembly (value, footprint) -> part
LCSC = {
    ('MX', FP_KEY): 'C2803348',         # Kailh CPG151101S11 MX hot-swap socket
    ('1N4148W', FP_DKEY): 'C81598',     # 1N4148W SOD-123 (basic part)
    ('10k', FP_RV): 'C17414',           # 0805 10k 1% (basic)
    ('5.1k', FP_RV): 'C27834',          # 0805 5.1k 1% (basic)
    ('100nF', FP_C): 'C49678',          # 0805 100nF X7R (basic)
    ('EC11E + switch', FP_ENC): 'C370986',   # Alps EC11E183440C, check push switch + stock
    ('TACT 6x6', 'Button_Switch_THT:SW_PUSH_6mm'): 'C381024',   # XKB TC-1102 6x6 THT, check height
    ('Ribbon 2x8', 'Connector_IDC:IDC-Header_2x08_P2.54mm_Vertical'): 'C3406',  # 2x8 box header
}
FP_TACT = 'Button_Switch_THT:SW_PUSH_6mm'
FP_HDR = 'Connector_IDC:IDC-Header_2x08_P2.54mm_Vertical'
FP_HOLE = 'MountingHole:MountingHole_3.2mm_M3'

# Ribbon header pinout. GPIO numbers follow pico/docs/pinmap.md, so the Pico on
# the breadboard runs the same firmware as the carrier board.
HEADER = [
    (1, '+3V3', '3V3(OUT)'), (2, 'GND', 'GND'),
    (3, 'COL0', 'GP16'), (4, 'COL1', 'GP17'), (5, 'COL2', 'GP18'), (6, 'COL3', 'GP19'),
    (7, 'ROW0', 'GP20'), (8, 'ROW1', 'GP21'), (9, 'ROW2', 'GP22'), (10, 'ROW3', 'GP26'),
    (11, 'ROW4', 'GP27'), (12, 'ROW5', 'GP28'),
    (13, 'ENC1_A', 'GP10'), (14, 'ENC1_B', 'GP11'), (15, 'ENC2_A', 'GP12'), (16, 'ENC2_B', 'GP13'),
]

# ---------------------------------------------------------------------------
# Board geometry (mm, origin top-left, y down)
# ---------------------------------------------------------------------------
BW, BH = 96.0, 156.0
PITCH = 19.05
KX0 = (BW - 4 * PITCH) / 2 + PITCH / 2      # first key centre x
KY0 = 42.5 + PITCH / 2                      # first key centre y
ENC_SHAFT = {'ENC1': (KX0, 16.0), 'ENC2': (KX0 + 3 * PITCH, 16.0)}
BTN_CENTRE = {'MINUS': (40.0, 16.0), 'PLUS': (56.0, 16.0)}
STRIP_Y = 33.0                              # row of small passives
HDR_PIN1 = (BW / 2 - 8.89, 149.0)
HOLES = [(4.0, 4.0), (BW - 4.0, 4.0), (4.0, BH - 4.0), (BW - 4.0, BH - 4.0)]

# part list: ref -> dict(lib, value, fp, conns, sch=(x, y), pcb=(x, y, rot, side))
PARTS = {}


def part(ref, lib, value, fp, conns, sch, pcb):
    PARTS[ref] = dict(lib=lib, value=value, fp=fp, conns=conns, sch=sch, pcb=pcb)


def build_parts():
    # 5x4 key matrix, identical to the carrier: diode anode on ROW, cathode toward the switch
    for r in range(5):
        for c in range(4):
            k = f'R{r + 1}C{c + 1}'
            node = f'K_{k}'
            xk, yk = KX0 + c * PITCH, KY0 + r * PITCH
            sx, sy = 30.48 + c * 45.72, 45.72 + r * 50.8
            part(f'SW_{k}', 'Switch:SW_Push', 'MX', FP_KEY, {'1': f'COL{c}', '2': node},
                 (sx, sy), (xk, yk, 0))
            # in the 5 mm gap under the switch housing
            part(f'D_{k}', 'Diode:1N4148W', '1N4148W', FP_DKEY, {'A': f'ROW{r}', 'K': node},
                 (sx, sy + 15.24), (xk, yk + PITCH / 2, 0))

    # encoders: 10k pull-ups and 5.1k + 100nF filters, A/B crossed exactly as the original
    strip = {'ENC1': [5.5 + 4 * i for i in range(6)], 'ENC2': [BW - 5.5 - 4 * (5 - i) for i in range(6)]}
    for i, (enc, col) in enumerate([('ENC1', 'COL0'), ('ENC2', 'COL1')]):
        x0 = 233.68 + i * 93.98
        sx, sy = ENC_SHAFT[enc]
        part(f'SW_{enc}', 'Device:RotaryEncoder_Switch', 'EC11E + switch', FP_ENC,
             {'A': f'{enc}_PA', 'B': f'{enc}_PB', 'C': 'GND', 'S1': f'{enc}_SW', 'S2': col},
             (x0, 50.8), (sx - 7.5, sy - 2.5, 0))
        xs = strip[enc]
        n = 1 + 4 * i
        part(f'R{n}', 'Device:R', '10k', FP_RV, {'1': '+3V3', '2': f'{enc}_PB'},
             (x0 - 7.62, 76.2), (xs[0], STRIP_Y, 90))
        part(f'R{n + 1}', 'Device:R', '10k', FP_RV, {'1': '+3V3', '2': f'{enc}_PA'},
             (x0 + 7.62, 76.2), (xs[1], STRIP_Y, 90))
        part(f'R{n + 2}', 'Device:R', '5.1k', FP_RV, {'1': f'{enc}_PB', '2': f'{enc}_A'},
             (x0 + 25.4, 76.2), (xs[2], STRIP_Y, 90))
        part(f'R{n + 3}', 'Device:R', '5.1k', FP_RV, {'1': f'{enc}_PA', '2': f'{enc}_B'},
             (x0 + 40.64, 76.2), (xs[3], STRIP_Y, 90))
        part(f'C{1 + 2 * i}', 'Device:C', '100nF', FP_C, {'1': f'{enc}_A', '2': 'GND'},
             (x0 + 25.4, 109.22), (xs[4], STRIP_Y, 90))
        part(f'C{2 + 2 * i}', 'Device:C', '100nF', FP_C, {'1': f'{enc}_B', '2': 'GND'},
             (x0 + 40.64, 109.22), (xs[5], STRIP_Y, 90))
        part(f'D{1 + i}', 'Diode:1N4148W', '1N4148W', FP_DV, {'A': 'ROW5', 'K': f'{enc}_SW'},
             (x0 + 17.78, 139.7), (38.0 + 4 * i, STRIP_Y, 90))

    # profile -/+ buttons, matrix row 5 columns 3 and 2 (same as the carrier)
    for i, (name, col, label) in enumerate([('MINUS', 'COL3', '-'), ('PLUS', 'COL2', '+')]):
        x0 = 238.76 + i * 55.88
        cx, cy = BTN_CENTRE[name]
        part(f'SW_{name}', 'Switch:SW_Push', 'TACT 6x6', FP_TACT, {'1': f'{name}_SW', '2': col},
             (x0, 177.8), (cx - 3.25, cy - 2.25, 0))
        part(f'D{3 + i}', 'Diode:1N4148W', '1N4148W', FP_DV, {'A': 'ROW5', 'K': f'{name}_SW'},
             (x0, 193.04), (54.0 + 4 * i, STRIP_Y, 90))

    part('J1', 'Connector_Generic:Conn_02x08_Odd_Even', 'Ribbon 2x8', FP_HDR,
         {str(n): net for n, net, _ in HEADER}, (360.68, 220.98), (HDR_PIN1[0], HDR_PIN1[1], 90))
    for i, (hx, hy) in enumerate(HOLES):
        part(f'H{i + 1}', 'Mechanical:MountingHole', 'M3', FP_HOLE, {}, (330.2 + i * 15.24, 160.02),
             (hx, hy, 0))


# ---------------------------------------------------------------------------
# Schematic
# ---------------------------------------------------------------------------
def write_footprints():
    """Project footprint library: the Kailh MX hot-swap socket.

    Drawn as a front-side footprint with X mirrored, then flipped to the back
    on the board (KiCad's left/right flip), which puts the socket pads on the
    bottom next to the standard MX pin holes as seen from the top.
    """
    import pcbnew
    mm = pcbnew.FromMM
    lib = os.path.join(OUT, PROJ_LIB + '.pretty')
    os.makedirs(lib, exist_ok=True)
    fp = pcbnew.FOOTPRINT(None)
    fp.SetFPID(pcbnew.LIB_ID(PROJ_LIB, 'SW_MX_Hotswap_Kailh'))
    fp.SetDescription('Cherry MX compatible switch in a Kailh CPG151101S11 hot-swap socket')
    fp.SetKeywords('MX hotswap Kailh keyboard')
    fp.SetAttributes(pcbnew.FP_SMD)

    def hole(x, y, d):
        p = pcbnew.PAD(fp)
        p.SetAttribute(pcbnew.PAD_ATTRIB_NPTH)
        p.SetShape(pcbnew.PAD_SHAPE_CIRCLE)
        p.SetSize(pcbnew.VECTOR2I(mm(d), mm(d)))
        p.SetDrillSize(pcbnew.VECTOR2I(mm(d), mm(d)))
        p.SetLayerSet(pcbnew.PAD.UnplatedHoleMask())
        p.SetPos0(pcbnew.VECTOR2I(mm(x), mm(y)))
        p.SetPosition(pcbnew.VECTOR2I(mm(x), mm(y)))
        p.SetNumber('')
        fp.Add(p)

    def smd(num, x, y):
        p = pcbnew.PAD(fp)
        p.SetAttribute(pcbnew.PAD_ATTRIB_SMD)
        p.SetShape(pcbnew.PAD_SHAPE_ROUNDRECT)
        p.SetRoundRectRadiusRatio(0.1)
        p.SetSize(pcbnew.VECTOR2I(mm(2.55), mm(2.5)))
        p.SetLayerSet(pcbnew.PAD.SMDMask())
        p.SetPos0(pcbnew.VECTOR2I(mm(x), mm(y)))
        p.SetPosition(pcbnew.VECTOR2I(mm(x), mm(y)))
        p.SetNumber(num)
        fp.Add(p)

    # X mirrored (see docstring): after the flip pad 1 is at (+5.842, -5.08) and pad 2 at (-7.085, -2.54)
    hole(0, 0, 4.0)
    hole(5.08, 0, 1.75)
    hole(-5.08, 0, 1.75)
    hole(3.81, -2.54, 3.0)
    hole(-2.54, -5.08, 3.0)
    smd('1', -5.842, -5.08)
    smd('2', 7.085, -2.54)

    def line(layer, a, b, w=0.12):
        s = pcbnew.FP_SHAPE(fp, pcbnew.SHAPE_T_SEGMENT)
        s.SetLayer(layer)
        s.SetStart0(pcbnew.VECTOR2I(mm(a[0]), mm(a[1])))
        s.SetEnd0(pcbnew.VECTOR2I(mm(b[0]), mm(b[1])))
        s.SetWidth(mm(w))
        fp.Add(s)

    def rect(layer, x0, y0, x1, y1, w=0.12):
        for a, b in [((x0, y0), (x1, y0)), ((x1, y0), (x1, y1)), ((x1, y1), (x0, y1)), ((x0, y1), (x0, y0))]:
            line(layer, a, b, w)

    rect(pcbnew.F_Fab, -7, -7, 7, 7, 0.1)                 # switch body
    rect(pcbnew.F_Fab, -4.0, -6.9, 4.4, -0.6, 0.1)        # socket body (approximate)
    rect(pcbnew.F_CrtYd, -8.7, -7.5, 8.7, 7.2, 0.05)
    fp.SetPosition(pcbnew.VECTOR2I(0, 0))
    fp.Reference().SetText('REF**')
    fp.Reference().SetPosition(pcbnew.VECTOR2I(0, mm(-8.5)))
    fp.Reference().SetLayer(pcbnew.F_SilkS)
    fp.Value().SetText('MX_Hotswap')
    fp.Value().SetPosition(pcbnew.VECTOR2I(0, mm(8.5)))
    fp.Value().SetLayer(pcbnew.F_Fab)
    pcbnew.FootprintSave(lib, fp)
    with open(os.path.join(OUT, 'fp-lib-table'), 'w') as f:
        f.write(f'(fp_lib_table\n  (lib (name "{PROJ_LIB}")(type "KiCad")(uri "${{KIPRJMOD}}/{PROJ_LIB}.pretty")'
                '(options "")(descr "duckyPad breakout"))\n)\n')


def write_schematic():
    lib = Library({})
    root_uuid = uid(PROJECT, 'root')
    s = Sheet(lib, PROJECT, 'duckyPad Pro - key and knob breakout', f'/{root_uuid}')
    s.sheet_no = 1
    s.generator = 'gen_breakout.py'
    s.rev = REV
    s.text('Key matrix, active-low like the carrier: columns driven low, rows use the Pico internal pull-ups.',
           20, 22)
    s.text('Diode anode on ROW, cathode toward the switch. No MCU or screen on this board.', 20, 27)
    s.text('Encoders: 10k pull-up, 5.1k + 100nF RC filter. Push switches and +/- are matrix row 5.', 215, 22)
    s.text('Ribbon header J1 -> Pico 2 W on a breadboard:', 215, 226)
    for i, (n, net, gp) in enumerate(HEADER):
        s.text(f'{n:>2}  {net:<7} {gp}', 215 + (i % 2) * 40, 232 + (i // 2) * 4.0, size=1.5)
    for ref, p in PARTS.items():
        x, y = p['sch']
        s.place(p['lib'], ref, p['value'], p['fp'], x, y, p['conns'])
    fn = os.path.join(OUT, PROJECT + '.kicad_sch')
    from sexpr import Sym
    s.save(fn, root_uuid, extra=[[Sym('sheet_instances'), [Sym('path'), '/', [Sym('page'), '1']]]])

    import json
    pro = {'meta': {'filename': PROJECT + '.kicad_pro', 'version': 1},
           'sheets': [[root_uuid, '']],
           'board': {'design_settings': {'rules': {'min_clearance': 0.2, 'min_track_width': 0.2}}},
           'boards': [], 'libraries': {'pinned_footprint_libs': [], 'pinned_symbol_libs': []},
           'text_variables': {}}
    with open(os.path.join(OUT, PROJECT + '.kicad_pro'), 'w') as f:
        json.dump(pro, f, indent=2)
    return fn


def netlist(sch):
    path = os.path.join(OUT, 'build', PROJECT + '.net')
    os.makedirs(os.path.dirname(path), exist_ok=True)
    subprocess.run(['kicad-cli', 'sch', 'export', 'netlist', '-o', path, sch], check=True,
                   stdout=subprocess.DEVNULL)
    tree = parse(open(path).read())
    pads = {}   # (ref, pad) -> net
    for n in find(find1(tree, 'nets'), 'net'):
        name = find1(n, 'name')[1].lstrip('/')
        for x in find(n, 'node'):
            pads[(find1(x, 'ref')[1], find1(x, 'pin')[1])] = name
    return pads


# ---------------------------------------------------------------------------
# PCB
# ---------------------------------------------------------------------------
def build_pcb(pads, route=True):
    import pcbnew
    mm = pcbnew.FromMM
    fplib = os.environ.get('KICAD7_FOOTPRINT_DIR', '/usr/share/kicad/footprints')

    pcb = os.path.join(OUT, PROJECT + '.kicad_pcb')
    if os.path.exists(pcb):
        os.remove(pcb)
    board = pcbnew.NewBoard(pcb)   # NewBoard (not BOARD()) sets up the project and net settings
    board.SetCopperLayerCount(2)
    ds = board.GetDesignSettings()
    nc = ds.m_NetSettings.m_DefaultNetClass
    nc.SetClearance(mm(0.2))
    nc.SetTrackWidth(mm(0.3))
    nc.SetViaDiameter(mm(0.7))
    nc.SetViaDrill(mm(0.35))
    ds.m_MinClearance = mm(0.2)
    ds.m_TrackMinWidth = mm(0.2)
    ds.m_ViasMinSize = mm(0.6)
    ds.m_MinThroughDrill = mm(0.3)
    ds.m_CopperEdgeClearance = mm(0.4)

    tb = board.GetTitleBlock()
    tb.SetTitle('duckyPad Pro - key and knob breakout')
    tb.SetRevision(REV)
    tb.SetComment(0, 'Generated by pico/hardware/tools/gen_breakout.py')

    nets = {}

    def net(name):
        if name not in nets:
            n = pcbnew.NETINFO_ITEM(board, name)
            board.Add(n)
            nets[name] = n
        return nets[name]

    for ref, p in PARTS.items():
        lib, name = p['fp'].split(':')
        libdir = os.path.join(OUT, lib + '.pretty') if lib == PROJ_LIB else os.path.join(fplib, lib + '.pretty')
        fp = pcbnew.FootprintLoad(libdir, name)
        fp.SetReference(ref)
        fp.SetValue(p['value'])
        fp.SetFPID(pcbnew.LIB_ID(lib, name))
        x, y, rot = p['pcb']
        fp.SetPosition(pcbnew.VECTOR2I(mm(x), mm(y)))
        fp.SetOrientationDegrees(rot)
        board.Add(fp)
        if p['fp'] in BOTTOM:
            fp.Flip(fp.GetPosition(), True)
        for pad in fp.Pads():
            key = (ref, pad.GetNumber())
            if key in pads:
                pad.SetNet(net(pads[key]))
        # keep the silkscreen tidy: hide values, shrink references
        fp.Value().SetVisible(False)
        r = fp.Reference()
        r.SetTextSize(pcbnew.VECTOR2I(mm(0.8), mm(0.8)))
        r.SetTextThickness(mm(0.12))
        if ref.startswith('H'):
            r.SetVisible(False)
        elif ref.startswith(('SW_R', 'D_R')):
            r.SetVisible(False)  # keys are numbered on the silkscreen instead
        elif ref.startswith(('R', 'C', 'D')) and not ref.startswith('D_'):
            r.SetPosition(pcbnew.VECTOR2I(mm(x), mm(y + (3.8 if ref.startswith('D') else 2.6))))
            r.SetTextAngleDegrees(90)

    # outline with rounded corners
    def seg(a, b):
        s = pcbnew.PCB_SHAPE(board, pcbnew.SHAPE_T_SEGMENT)
        s.SetStart(pcbnew.VECTOR2I(mm(a[0]), mm(a[1])))
        s.SetEnd(pcbnew.VECTOR2I(mm(b[0]), mm(b[1])))
        s.SetLayer(pcbnew.Edge_Cuts)
        s.SetWidth(mm(0.1))
        board.Add(s)

    def arc(c, start, end):
        a = pcbnew.PCB_SHAPE(board, pcbnew.SHAPE_T_ARC)
        a.SetCenter(pcbnew.VECTOR2I(mm(c[0]), mm(c[1])))
        a.SetStart(pcbnew.VECTOR2I(mm(start[0]), mm(start[1])))
        a.SetEnd(pcbnew.VECTOR2I(mm(end[0]), mm(end[1])))
        a.SetLayer(pcbnew.Edge_Cuts)
        a.SetWidth(mm(0.1))
        board.Add(a)

    R = 3.0
    seg((R, 0), (BW - R, 0)); seg((BW, R), (BW, BH - R))
    seg((BW - R, BH), (R, BH)); seg((0, BH - R), (0, R))
    arc((BW - R, R), (BW - R, 0), (BW, R)); arc((BW - R, BH - R), (BW, BH - R), (BW - R, BH))
    arc((R, BH - R), (R, BH), (0, BH - R)); arc((R, R), (0, R), (R, 0))

    def text(s, x, y, size=1.2, layer=pcbnew.F_SilkS, mirror=False, just=None):
        t = pcbnew.PCB_TEXT(board)
        t.SetText(s)
        t.SetPosition(pcbnew.VECTOR2I(mm(x), mm(y)))
        t.SetLayer(layer)
        t.SetTextSize(pcbnew.VECTOR2I(mm(size), mm(size)))
        t.SetTextThickness(mm(size * 0.15))
        if mirror:
            t.SetMirrored(True)
        if just is not None:
            t.SetHorizJustify(just)
        board.Add(t)

    text(f'duckyPad Pico breakout {REV}', BW / 2, 4.0, 1.3)
    for enc, (sx, sy) in ENC_SHAFT.items():
        text(enc, sx, sy + 9.2, 1.0)
    for name, (cx, cy) in BTN_CENTRE.items():
        text({'MINUS': 'PROFILE -', 'PLUS': 'PROFILE +'}[name], cx, cy + 5.2, 0.9)
    def silk_rect(x0, y0, x1, y1):
        for a, b in [((x0, y0), (x1, y0)), ((x1, y0), (x1, y1)), ((x1, y1), (x0, y1)), ((x0, y1), (x0, y0))]:
            s = pcbnew.PCB_SHAPE(board, pcbnew.SHAPE_T_SEGMENT)
            s.SetStart(pcbnew.VECTOR2I(mm(a[0]), mm(a[1])))
            s.SetEnd(pcbnew.VECTOR2I(mm(b[0]), mm(b[1])))
            s.SetLayer(pcbnew.F_SilkS)
            s.SetWidth(mm(0.12))
            board.Add(s)

    for r in range(5):
        for c in range(4):
            xk, yk = KX0 + c * PITCH, KY0 + r * PITCH
            silk_rect(xk - 7, yk - 7, xk + 7, yk + 7)
            text(str(r * 4 + c + 1), KX0 + c * PITCH + 7.0, KY0 + r * PITCH + PITCH / 2, 1.0)
    hx, hy = HDR_PIN1
    # pinout legend beside the header: odd pins (bottom row) left, even pins (top row) right
    L, Rj = pcbnew.GR_TEXT_H_ALIGN_LEFT, pcbnew.GR_TEXT_H_ALIGN_RIGHT
    text('J1 odd row', 9.0, 140.3, 0.9, just=L)
    text('J1 even row', BW - 9.0, 140.3, 0.9, just=Rj)
    for i, (n, nname, gp) in enumerate(HEADER):
        row = i // 2
        if n % 2:
            text(f'{n} {nname} {gp}', 9.0, 142.1 + row * 1.6, 0.9, just=L)
        else:
            text(f'{gp} {nname} {n}', BW - 9.0, 142.1 + row * 1.6, 0.9, just=Rj)

    if route:
        from gridroute import route_board
        failed = route_board(board, BW, BH)
        for f in failed:
            print('UNROUTED', f)
    add_ground(board)
    board.Save(pcb)
    # fill the zones on a freshly loaded board so the fill sees the saved design rules
    board = pcbnew.LoadBoard(pcb)
    pcbnew.ZONE_FILLER(board).Fill(board.Zones())
    board.Save(pcb)
    return pcb


def add_ground(board):
    import pcbnew
    mm = pcbnew.FromMM
    gnd = board.FindNet('GND')
    for layer in (pcbnew.F_Cu, pcbnew.B_Cu):
        z = pcbnew.ZONE(board)
        z.SetLayer(layer)
        z.SetNet(gnd)
        z.SetLocalClearance(mm(0.3))
        z.SetMinThickness(mm(0.25))
        z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL)
        z.SetThermalReliefGap(mm(0.4))
        z.SetThermalReliefSpokeWidth(mm(0.5))
        o = z.Outline()
        o.NewOutline()
        for x, y in [(0.5, 0.5), (BW - 0.5, 0.5), (BW - 0.5, BH - 0.5), (0.5, BH - 0.5)]:
            o.Append(mm(x), mm(y))
        board.Add(z)


BOM_DESC = {
    FP_KEY: 'Kailh MX hot-swap socket (switches push in, no soldering)',
    FP_DKEY: '1N4148W switching diode, SOD-123',
    FP_RV: 'Resistor 0805 1%',
    FP_C: 'Ceramic capacitor 0805 X7R 50 V',
    FP_ENC: 'Rotary encoder with push switch, 20 mm shaft (Alps EC11E style)',
    FP_TACT: 'Tactile switch 6x6 mm through-hole',
    FP_HDR: '2x8 shrouded box header 2.54 mm, through-hole',
}


def write_bom():
    """JLCPCB assembly BOM: Comment, Designator, Footprint, LCSC Part #."""
    import csv
    groups = {}
    for ref, p in PARTS.items():
        if p['fp'] == FP_HOLE:
            continue
        groups.setdefault((p['value'], p['fp']), []).append(ref)
    path = os.path.join(OUT, 'fab', PROJECT + '_bom_jlcpcb.csv')
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'w', newline='') as f:
        w = csv.writer(f)
        w.writerow(['Comment', 'Designator', 'Footprint', 'LCSC Part #', 'Quantity', 'Description'])
        for (val, fp), refs in sorted(groups.items(), key=lambda g: -len(g[1])):
            w.writerow([val, ','.join(sorted(refs)), fp.split(':')[1], LCSC.get((val, fp), ''),
                        len(refs), BOM_DESC.get(fp, '')])
    return path


def write_cpl(pcb):
    """JLCPCB placement (CPL) file, in KiCad's position-file convention (Y up, mm)."""
    import csv
    import pcbnew
    board = pcbnew.LoadBoard(pcb)
    path = os.path.join(OUT, 'fab', PROJECT + '_cpl_jlcpcb.csv')
    with open(path, 'w', newline='') as f:
        w = csv.writer(f)
        w.writerow(['Designator', 'Mid X', 'Mid Y', 'Layer', 'Rotation'])
        for fp in sorted(board.GetFootprints(), key=lambda f: f.GetReference()):
            ref = fp.GetReference()
            if PARTS[ref]['fp'] == FP_HOLE:
                continue
            pos = fp.GetPosition()
            rot = fp.GetOrientationDegrees() % 360
            w.writerow([ref, f'{pcbnew.ToMM(pos.x):.3f}mm', f'{-pcbnew.ToMM(pos.y):.3f}mm',
                        'Bottom' if fp.IsFlipped() else 'Top', f'{rot:.0f}'])
    return path


def export_fab(sch, pcb):
    fab = os.path.join(OUT, 'fab')
    gerb = os.path.join(fab, 'gerbers')
    os.makedirs(gerb, exist_ok=True)
    for f in os.listdir(gerb):
        os.remove(os.path.join(gerb, f))
    run = lambda *a: subprocess.run(['kicad-cli', *a], check=True, stdout=subprocess.DEVNULL)
    run('pcb', 'export', 'gerbers', '-o', gerb + '/', '--no-x2', '--subtract-soldermask',
        '-l', 'F.Cu,B.Cu,F.Paste,B.Paste,F.SilkS,B.SilkS,F.Mask,B.Mask,Edge.Cuts', pcb)
    run('pcb', 'export', 'drill', '-o', gerb + '/', '--format', 'excellon', '--excellon-separate-th',
        '--generate-map', '--map-format', 'gerberx2', pcb)
    import shutil
    shutil.make_archive(os.path.join(fab, PROJECT + '_gerbers'), 'zip', gerb)
    shutil.rmtree(gerb)
    run('sch', 'export', 'pdf', '-o', os.path.join(OUT, PROJECT + '_schematic.pdf'), sch)
    run('pcb', 'export', 'pdf', '-o', os.path.join(OUT, PROJECT + '_pcb.pdf'),
        '-l', 'F.Cu,F.SilkS,Edge.Cuts', '--include-border-title', pcb)
    write_bom()
    write_cpl(pcb)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--no-route', action='store_true', help='place parts only, do not autoroute')
    ap.add_argument('--no-fab', action='store_true', help='skip Gerbers, drill files, PDFs and BOM')
    args = ap.parse_args()
    os.makedirs(OUT, exist_ok=True)
    build_parts()
    write_footprints()
    sch = write_schematic()
    pads = netlist(sch)
    pcb = build_pcb(pads, not args.no_route)
    if not args.no_fab:
        export_fab(sch, pcb)
    print('wrote', sch)
    print('wrote', pcb)


if __name__ == '__main__':
    main()
