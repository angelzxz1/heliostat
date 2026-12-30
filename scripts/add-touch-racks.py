# Agrega a shared/racks.json los dos equipos de pantalla tactil (Nebula NB-6 y Pulsar PS-8).
# El orden de los parametros es el orden de automatizacion y coincide con los enums de
# source/racks/nebula/Nebula.h y source/racks/pulsar/Pulsar.h (lo comprueba tests/TestMain.cpp).
import json, math, sys, pathlib

path = pathlib.Path(__file__).resolve().parent.parent / 'shared' / 'racks.json'
d = json.loads(path.read_text(encoding='utf-8'))
d['racks'] = [r for r in d['racks'] if r['key'] not in ('nebula', 'pulsar')]

def knob(id, name, unit, law, scale, labels, pos):
    return {'id': id, 'name': name, 'kind': 'knob', 'unit': unit, 'law': law, 'scale': scale, 'labels': labels, 'def': round(pos, 4)}
def sel(id, name, options, i, unit=''):
    p = {'id': id, 'name': name, 'kind': 'sel', 'options': options, 'def': i}
    if unit: p['unit'] = unit
    return p
def tog(id, name, on):
    return {'id': id, 'name': name, 'kind': 'toggle', 'def': on}

def logpos(scale, v):
    # posicion de un valor en una escala log de 5 marcas (tramos de 0.25)
    for i in range(4):
        a, b = scale[i], scale[i + 1]
        if a <= v <= b:
            return 0.25 * i + 0.25 * math.log(v / a) / math.log(b / a)
    return 0.0 if v < scale[0] else 1.0
def linpos(scale, v):
    for i in range(4):
        a, b = scale[i], scale[i + 1]
        if a <= v <= b:
            return 0.25 * i + 0.25 * (v - a) / (b - a)
    return 0.0 if v < scale[0] else 1.0

THR = [-60, -45, -30, -15, 0]
RNG = [-24, -12, 0, 6, 12]
ATT = [0.5, 2, 8, 30, 120]
REL = [10, 40, 120, 400, 1500]
GAIN12 = [-12, -6, 0, 6, 12]

def band(prefix, name):
    return [
        knob(f'{prefix}_thresh', f'{name} THRESH', 'dB', 'lin', THR, ['-60', '-45', '-30', '-15', '0'], linpos(THR, -20)),
        knob(f'{prefix}_range', f'{name} RANGE', 'dB', 'lin', RNG, ['-24', '-12', '0', '+6', '+12'], linpos(RNG, -6)),
        knob(f'{prefix}_attack', f'{name} ATTACK', 'ms', 'log', ATT, ['.5', '2', '8', '30', '120'], 0.5),
        knob(f'{prefix}_release', f'{name} RELEASE', 'ms', 'log', REL, ['10', '40', '120', '400', '1.5s'], 0.5),
        knob(f'{prefix}_gain', f'{name} GAIN', 'dB', 'lin', GAIN12, ['-12', '-6', '0', '+6', '+12'], 0.5),
        tog(f'{prefix}_solo', f'{name} SOLO', False),
        tog(f'{prefix}_on', f'{name} ON', True),
    ]

DYNF = [30, 150, 700, 3000, 15000]
DYNQ = [0.3, 0.7, 1.5, 3.5, 8]
def dyn(prefix, name, f):
    return [
        tog(f'{prefix}_on', f'{name} ON', False),
        knob(f'{prefix}_freq', f'{name} FREQ', 'Hz', 'log', DYNF, ['30', '150', '700', '3k', '15k'], logpos(DYNF, f)),
        knob(f'{prefix}_q', f'{name} Q', '', 'log', DYNQ, ['.3', '.7', '1.5', '3.5', '8'], 0.5),
        knob(f'{prefix}_thresh', f'{name} THRESH', 'dB', 'lin', THR, ['-60', '-45', '-30', '-15', '0'], linpos(THR, -30)),
        knob(f'{prefix}_range', f'{name} RANGE', 'dB', 'lin', RNG, ['-24', '-12', '0', '+6', '+12'], linpos(RNG, -6)),
        knob(f'{prefix}_attack', f'{name} ATTACK', 'ms', 'log', ATT, ['.5', '2', '8', '30', '120'], logpos(ATT, 4)),
        knob(f'{prefix}_release', f'{name} RELEASE', 'ms', 'log', REL, ['10', '40', '120', '400', '1.5s'], logpos(REL, 80)),
        knob(f'{prefix}_gain', f'{name} GAIN', 'dB', 'lin', GAIN12, ['-12', '-6', '0', '+6', '+12'], 0.5),
        tog(f'{prefix}_solo', f'{name} SOLO', False),
    ]

X1, X2, X3 = [30, 60, 120, 250, 500], [250, 500, 1000, 2000, 4000], [2000, 3000, 5000, 8000, 12000]
nebula_params = [
    knob('xover1', 'XOVER LOW', 'Hz', 'log', X1, ['30', '60', '120', '250', '500'], 0.5),
    knob('xover2', 'XOVER MID', 'Hz', 'log', X2, ['250', '500', '1k', '2k', '4k'], 0.5),
    knob('xover3', 'XOVER HIGH', 'Hz', 'log', X3, ['2k', '3k', '5k', '8k', '12k'], 0.5),
    *band('b1', 'LOW'), *band('b2', 'LO-MID'), *band('b3', 'HI-MID'), *band('b4', 'HIGH'),
    *dyn('d1', 'DYN 1', 250), *dyn('d2', 'DYN 2', 3500),
    knob('ratio', 'RATIO', ':1', 'step', [1.5, 2, 3, 4, 8], ['1.5', '2', '3', '4', '8'], 0.5),
    knob('knee', 'KNEE', 'dB', 'lin', [0, 3, 6, 9, 12], ['0', '3', '6', '9', '12'], 0.5),
    tog('auto', 'AUTO REL', False),
    knob('output', 'OUTPUT', 'dB', 'lin', GAIN12, ['-12', '-6', '0', '+6', '+12'], 0.5),
    knob('mix', 'MIX', '%', 'lin', [0, 25, 50, 75, 100], ['0', '25', '50', '75', '100'], 1.0),
    tog('power', 'POWER', True),
]

EQF = [10, 100, 1000, 10000, 30000]
EQG = [-30, -15, 0, 15, 30]
EQQ = [0.1, 0.4, 1, 4, 40]
TYPES = ['BELL', 'LOW SHELF', 'HIGH SHELF', 'LOW CUT', 'HIGH CUT', 'NOTCH', 'BAND PASS', 'TILT']
DEF_F = [50, 120, 300, 700, 1500, 3500, 8000, 14000]
pulsar_params = []
for n in range(1, 9):
    p = f'e{n}'
    pulsar_params += [
        tog(f'{p}_on', f'B{n} ON', False),
        sel(f'{p}_type', f'B{n} TYPE', TYPES, 0),
        knob(f'{p}_freq', f'B{n} FREQ', 'Hz', 'log', EQF, ['10', '100', '1k', '10k', '30k'], logpos(EQF, DEF_F[n - 1])),
        knob(f'{p}_gain', f'B{n} GAIN', 'dB', 'lin', EQG, ['-30', '-15', '0', '+15', '+30'], 0.5),
        knob(f'{p}_q', f'B{n} Q', '', 'log', EQQ, ['.1', '.4', '1', '4', '40'], 0.5),
        sel(f'{p}_slope', f'B{n} SLOPE', ['6', '12', '24', '48', '96'], 2, 'dB/oct'),
        sel(f'{p}_place', f'B{n} PLACE', ['STEREO', 'LEFT', 'RIGHT', 'MID', 'SIDE'], 0),
        knob(f'{p}_range', f'B{n} DYN RANGE', 'dB', 'lin', EQG, ['-30', '-15', '0', '+15', '+30'], 0.5),
        knob(f'{p}_thresh', f'B{n} DYN THRESH', 'dB', 'lin', THR, ['-60', '-45', '-30', '-15', '0'], 0.5),
    ]
pulsar_params += [
    knob('output', 'OUTPUT', 'dB', 'lin', GAIN12, ['-12', '-6', '0', '+6', '+12'], 0.5),
    sel('analyzer', 'ANALYZER', ['OFF', 'PRE', 'POST', 'PRE+POST'], 3),
    tog('power', 'POWER', True),
]

nebula = {
    'key': 'nebula', 'name': 'Nebula', 'code': 'NB-6', 'type': 'MULTIBANDA', 'fn': 'MULTIBAND DYNAMICS', 'u': 3,
    'group': 'MEZCLA', 'color': '#C0577F', 'ink': '#1b1a18',
    'gf': 'M7 22 H13 V33 H7 Z M17 13 H23 V33 H17 Z M27 18 H33 V33 H27 Z', 'gs': 'M5 8 H35',
    'params': nebula_params,
}
pulsar = {
    'key': 'pulsar', 'name': 'Pulsar', 'code': 'PS-8', 'type': 'EQ DINÁMICO', 'fn': 'DYNAMIC EQ', 'u': 3,
    'group': 'MEZCLA', 'color': '#4E8FB8', 'ink': '#1b1a18',
    'gf': 'M23.5 13 A3.5 3.5 0 1 1 23.49 13 Z', 'gs': 'M4 27 C11 27 13 13 20 13 C27 13 27 31 36 25',
    'params': pulsar_params,
}
assert len(nebula_params) == 55, len(nebula_params)
assert len(pulsar_params) == 75, len(pulsar_params)
d['racks'] += [nebula, pulsar]
path.write_text(json.dumps(d, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
print('ok', len(d['racks']), 'racks')
