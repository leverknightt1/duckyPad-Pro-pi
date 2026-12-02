"""Tiny KiCad 7 schematic writer.

Places library symbols at rotation 0 and connects every pin through a short
wire stub ending in a global label, a power symbol or a no-connect flag.
Connectivity is by name, so the generated sheets are electrically exact and
pass ERC, while staying readable as a block-per-function drawing.
"""
import copy
import math
import os
import uuid as _uuid

from sexpr import Sym, dump, find, find1, parse

KICAD_SYM_DIR = os.environ.get('KICAD7_SYMBOL_DIR', '/usr/share/kicad/symbols')
POWER_NETS = {'GND', '+3V3', 'VBUS', '+12V', '+3V3_LED'}
POWER_LIB = {'GND': 'power:GND', '+3V3': 'power:+3V3', 'VBUS': 'power:VBUS',
             '+12V': 'power:+12V', '+3V3_LED': 'duckypad_pico:+3V3_LED'}
STUB = 2.54

_ns = _uuid.UUID('6b3e1a52-6d6f-4c1e-9a6e-6475636b7970')


def uid(*key):
    return str(_uuid.uuid5(_ns, '/'.join(str(k) for k in key)))


class Library:
    def __init__(self, extra_libs):
        self.files = dict(extra_libs)
        self.cache = {}

    def _lib(self, lib):
        if lib not in self.cache:
            path = self.files.get(lib, os.path.join(KICAD_SYM_DIR, lib + '.kicad_sym'))
            tree = parse(open(path).read())
            self.cache[lib] = {s[1]: s for s in find(tree, 'symbol')}
        return self.cache[lib]

    def flat(self, lib_id):
        """Return the symbol with `extends` resolved, named 'Lib:Name'."""
        lib, name = lib_id.split(':')
        syms = self._lib(lib)
        child = syms[name]
        ext = find1(child, 'extends')
        if not ext:
            out = copy.deepcopy(child)
        else:
            base = copy.deepcopy(syms[ext[1]])
            out = [x for x in base if not (isinstance(x, list) and x[0] == 'property')]
            props = find(child, 'property')
            idx = next(i for i, x in enumerate(out) if isinstance(x, list) and x[0] == 'symbol')
            out[idx:idx] = copy.deepcopy(props)
            for u in find(out, 'symbol'):
                u[1] = name + u[1][len(ext[1]):]
        out[1] = lib_id
        return out

    def pins(self, lib_id):
        sym = self.flat(lib_id)
        res = []
        for u in find(sym, 'symbol'):
            for p in find(u, 'pin'):
                at = find1(p, 'at')
                res.append(dict(num=find1(p, 'number')[1], name=find1(p, 'name')[1],
                                x=float(at[1]), y=float(at[2]), ang=float(at[3]),
                                hidden='hide' in p))
        return res


def _eff(size=1.27, justify=None, hide=False):
    e = [Sym('effects'), [Sym('font'), [Sym('size'), size, size]]]
    if justify:
        e.append([Sym('justify')] + [Sym(j) for j in justify.split()])
    if hide:
        e.append(Sym('hide'))
    return e


class Sheet:
    def __init__(self, lib, project, title, path):
        self.lib, self.project, self.title = lib, project, title
        self.path = path            # instance path, e.g. "/<root>/<sheet>"
        self.items = []
        self.used = {}
        self.refs = set()
        self.generator = 'gen_carrier.py'

    def _prop(self, name, val, x, y, hide=False, justify=None, ang=0):
        return [Sym('property'), name, val, [Sym('at'), x, y, ang], _eff(justify=justify, hide=hide)]

    def _lib_prop(self, name, val, lib_id, x, y, hide=False):
        """Place a field where the library symbol puts it (lib is Y-up)."""
        for p in find(self.used[lib_id], 'property'):
            if p[1] == name:
                at = find1(p, 'at')
                eff = find1(p, 'effects')
                just = find1(eff, 'justify') if eff else None
                j = ' '.join(str(a) for a in just[1:]) if just else None
                ang = float(at[3]) if len(at) > 3 else 0
                return self._prop(name, val, x + float(at[1]), y - float(at[2]), hide=hide, justify=j, ang=ang)
        return self._prop(name, val, x + 2.54, y, hide=hide, justify='left')

    def _symbol(self, lib_id, ref, value, fp, x, y, rot=0, pins=(), ref_hide=False, extra=(), vpos=None):
        if lib_id not in self.used:
            self.used[lib_id] = self.lib.flat(lib_id)
        u = uid(self.path, ref, lib_id, x, y)
        s = [Sym('symbol'), [Sym('lib_id'), lib_id], [Sym('at'), x, y, rot], [Sym('unit'), 1],
             [Sym('in_bom'), Sym('no' if ref.startswith('#') else 'yes')],
             [Sym('on_board'), Sym('no' if ref.startswith('#') else 'yes')],
             [Sym('dnp'), Sym('no')], [Sym('uuid'), u],
             self._lib_prop('Reference', ref, lib_id, x, y, ref_hide),
             (self._prop('Value', value, vpos[0], vpos[1]) if vpos else
              self._lib_prop('Value', value, lib_id, x, y)),
             self._prop('Footprint', fp, x, y, hide=True),
             self._prop('Datasheet', '~', x, y, hide=True)]
        for k, v in extra:
            s.append(self._prop(k, v, x, y, hide=True))
        for p in pins:
            s.append([Sym('pin'), p, [Sym('uuid'), uid(u, 'pin', p)]])
        s.append([Sym('instances'), [Sym('project'), self.project,
                  [Sym('path'), self.path, [Sym('reference'), ref], [Sym('unit'), 1]]]])
        self.items.append(s)
        return u

    def wire(self, x1, y1, x2, y2):
        self.items.append([Sym('wire'), [Sym('pts'), [Sym('xy'), x1, y1], [Sym('xy'), x2, y2]],
                           [Sym('stroke'), [Sym('width'), 0], [Sym('type'), Sym('default')]],
                           [Sym('uuid'), uid(self.path, 'w', x1, y1, x2, y2)]])

    def glabel(self, net, x, y, ang):
        just = {0: 'left', 180: 'right', 90: 'left', 270: 'right'}[ang]
        self.items.append([Sym('global_label'), net, [Sym('shape'), Sym('bidirectional')],
                           [Sym('at'), x, y, ang], [Sym('fields_autoplaced')],
                           _eff(justify=just), [Sym('uuid'), uid(self.path, 'gl', net, x, y)],
                           [Sym('property'), 'Intersheetrefs', '${INTERSHEET_REFS}',
                            [Sym('at'), x, y, 0], _eff(hide=True)]])

    def power(self, net, x, y, away):
        self._pwr_n = getattr(self, '_pwr_n', 0) + 1
        ref = f'#PWR{self.sheet_no}{self._pwr_n:03d}'
        lib_id = POWER_LIB[net]
        # GND body hangs "down" from its pin, supply symbols point "up".
        down = net == 'GND'
        dx, dy = away
        if down:
            rot = {(0, 1): 0, (0, -1): 180, (1, 0): 90, (-1, 0): 270}[(dx, dy)]
        else:
            rot = {(0, -1): 0, (0, 1): 180, (1, 0): 270, (-1, 0): 90}[(dx, dy)]
        vy = y + (5.08 if (down and rot == 0) or (not down and rot == 180) else -3.81)
        self._symbol(lib_id, ref, net, '', x, y, rot, pins=['1'], ref_hide=True, vpos=(x, vy))

    def noconnect(self, x, y):
        self.items.append([Sym('no_connect'), [Sym('at'), x, y], [Sym('uuid'), uid(self.path, 'nc', x, y)]])

    def text(self, s, x, y, size=2.0):
        self.items.append([Sym('text'), s, [Sym('at'), x, y, 0], _eff(size=size, justify='left'),
                           [Sym('uuid'), uid(self.path, 'txt', s, x, y)]])

    def place(self, lib_id, ref, value, fp, x, y, conns, extra=()):
        """conns: {pin number or pin name: net | None (no-connect)}"""
        assert ref not in self.refs, ref
        self.refs.add(ref)
        pins = self.lib.pins(lib_id)
        self._symbol(lib_id, ref, value, fp, x, y, pins=[p['num'] for p in pins], extra=extra)
        groups = {}
        for p in pins:
            groups.setdefault((p['x'], p['y'], p['ang']), []).append(p)
        seen = set()
        for (px, py, ang), grp in groups.items():
            net = 'unset'
            for p in grp:
                for key in (p['num'], p['name']):
                    if key in conns:
                        net = conns[key]
                        seen.add(key)
            if net == 'unset':
                raise KeyError(f'{ref}: pin {[p["num"] for p in grp]} not assigned')
            ex, ey = x + px, y - py
            a = math.radians(ang)
            away = (int(round(-math.cos(a))), int(round(math.sin(a))))
            if net is None:
                self.noconnect(ex, ey)
                continue
            tx, ty = ex + away[0] * STUB, ey + away[1] * STUB
            self.wire(ex, ey, tx, ty)
            if net in POWER_NETS and away[0] == 0:
                self.power(net, tx, ty, away)
            else:
                lang = {(1, 0): 0, (-1, 0): 180, (0, -1): 90, (0, 1): 270}[away]
                self.glabel(net, tx, ty, lang)
        unknown = set(conns) - seen
        assert not unknown, f'{ref}: unknown pins {unknown}'

    def tree(self, sheet_uuid, paper='A3', sheets=()):
        root = [Sym('kicad_sch'), [Sym('version'), 20230121], [Sym('generator'), Sym('eeschema')],
                [Sym('uuid'), sheet_uuid], [Sym('paper'), paper],
                [Sym('title_block'), [Sym('title'), self.title], [Sym('rev'), getattr(self, 'rev', 'P1')],
                 [Sym('company'), 'duckyPad Pro RP2350 port'],
                 [Sym('comment'), 1, f'Generated by pico/hardware/tools/{self.generator} - edit the script, not this file']],
                [Sym('lib_symbols')] + list(self.used.values())]
        root += self.items
        root += list(sheets)
        return root

    def save(self, fn, sheet_uuid, paper='A3', sheets=(), extra=()):
        t = self.tree(sheet_uuid, paper, sheets) + list(extra)
        with open(fn, 'w') as f:
            f.write(dump(t) + '\n')
