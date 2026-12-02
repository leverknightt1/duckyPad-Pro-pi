#!/usr/bin/env python3
"""Sanity checks on a KiCad netlist exported from the carrier schematic.

kicad-cli sch export netlist -o carrier.net ../carrier/duckypad_pico_carrier.kicad_sch
python3 check_netlist.py carrier.net
"""
import sys
from sexpr import parse, find, find1

net = parse(open(sys.argv[1]).read())
nets = {}
for n in find(find1(net, 'nets'), 'net'):
    name = find1(n, 'name')[1].lstrip('/')
    nets[name] = [(find1(x, 'ref')[1], find1(x, 'pin')[1], (find1(x, 'pintype') or [0, '?'])[1])
                  for x in find(n, 'node')]

# Nets carrying a PWR_FLAG in the schematic (flags are not exported to the netlist)
FLAGGED = {'GND', 'AUX_VBUS'}

errors = 0
for name, nodes in sorted(nets.items()):
    real = [x for x in nodes if not x[0].startswith('#')]
    if len(real) < 2 and not name.startswith('unconnected'):
        print(f'SINGLE-PIN NET {name}: {nodes}')
        errors += 1
    types = [t for _, _, t in nodes]
    if name not in FLAGGED and any(t.startswith('power_in') for t in types) and not any(t.startswith('power_out') for t in types):
        print(f'UNDRIVEN POWER NET {name}: {types}')
        errors += 1
    if sum(t.startswith('power_out') for t in types) > 1:
        print(f'MULTIPLE POWER DRIVERS {name}')
        errors += 1

pico = {}
for name, nodes in nets.items():
    for ref, pin, _ in nodes:
        if ref == 'U1':
            pico[int(pin)] = name
for p in sorted(pico):
    print(f'U1.{p:<2} -> {pico[p]}')
print(f'{len(nets)} nets, {errors} problems')
sys.exit(1 if errors else 0)
