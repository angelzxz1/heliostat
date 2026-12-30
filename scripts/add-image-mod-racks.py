# Agrega a shared/racks.json Parallax PX-4 (imagen estereo por bandas, 2U) y Orbit OB-2
# (phaser / flanger / tremolo, 2U). El orden de los parametros es el de automatizacion y coincide
# con los enums de source/racks/parallax/Parallax.h y source/racks/orbit/Orbit.h (lo comprueba
# tests/TestMain.cpp).
import json, pathlib

path = pathlib.Path(__file__).resolve().parent.parent / 'shared' / 'racks.json'
d = json.loads(path.read_text(encoding='utf-8'))
d['racks'] = [r for r in d['racks'] if r['key'] not in ('parallax', 'orbit')]

def knob(id, name, unit, law, scale, labels, pos, ends=None):
    k = {'id': id, 'name': name, 'kind': 'knob', 'unit': unit, 'law': law, 'scale': scale, 'labels': labels, 'def': pos}
    if ends: k['ends'] = ends
    return k
def sel(id, name, options, i):
    return {'id': id, 'name': name, 'kind': 'sel', 'options': options, 'def': i}
def tog(id, name, on):
    return {'id': id, 'name': name, 'kind': 'toggle', 'def': on}
METER_MODE = sel('meter_mode', 'VU / LED', ['analog', 'digital'], 0)
PCT = [0, 25, 50, 75, 100]
PCT_L = ['0', '25', '50', '75', '100']
G12 = [-12, -6, 0, 6, 12]
G12_L = ['-12', '-6', '0', '+6', '+12']
WIDTH = [0, 50, 100, 150, 200]
WIDTH_L = ['0', '50', '100', '150', '200']

parallax = {
    'key': 'parallax', 'name': 'Parallax', 'code': 'PX-4', 'type': 'IMAGEN ESTÉREO', 'fn': 'STEREO IMAGER', 'u': 2,
    'group': 'UTILIDADES', 'color': '#5872C4', 'ink': '#1b1a18',
    'gf': 'M20 27 A3 3 0 1 1 19.99 27 Z',
    'gs': 'M20 27 L7 10 M20 27 L33 10 M20 27 V8',
    'params': [
        knob('mono_bass', 'MONO BASS', 'Hz', 'log', [None, 60, 120, 200, 300], ['OFF', '60', '120', '200', '300'], 0.0, 'offLow'),
        knob('balance', 'BALANCE', 'pan', 'lin', [-100, -50, 0, 50, 100], ['L', 'L50', 'C', 'R50', 'R'], 0.5),
        knob('width_lo', 'LOW · WIDTH', '%', 'lin', WIDTH, WIDTH_L, 0.5),
        knob('width_lm', 'LO-MID · WIDTH', '%', 'lin', WIDTH, WIDTH_L, 0.5),
        knob('width_hm', 'HI-MID · WIDTH', '%', 'lin', WIDTH, WIDTH_L, 0.5),
        knob('width_hi', 'HIGH · WIDTH', '%', 'lin', WIDTH, WIDTH_L, 0.5),
        knob('x1', 'LOW / LO-MID', 'Hz', 'log', [40, 80, 150, 250, 400], ['40', '80', '150', '250', '400'], 0.5),
        knob('x2', 'LO-MID / HI-MID', 'Hz', 'log', [400, 700, 1200, 2400, 4000], ['400', '700', '1.2k', '2.4k', '4k'], 0.5),
        knob('x3', 'HI-MID / HIGH', 'Hz', 'log', [2500, 4000, 6000, 10000, 16000], ['2.5k', '4k', '6k', '10k', '16k'], 0.5),
        knob('space', 'SPACE', '%', 'lin', PCT, PCT_L, 0.0),
        knob('output', 'OUTPUT', 'dB', 'lin', G12, G12_L, 0.5),
        sel('meter', 'METER', ['OUT', 'CORR'], 1),
        tog('solo_lo', 'LOW · SOLO', False),
        tog('solo_lm', 'LO-MID · SOLO', False),
        tog('solo_hm', 'HI-MID · SOLO', False),
        tog('solo_hi', 'HIGH · SOLO', False),
        tog('side', 'SIDE', False),
        tog('power', 'POWER', True),
        METER_MODE,
    ],
}
orbit = {
    'key': 'orbit', 'name': 'Orbit', 'code': 'OB-2', 'type': 'MODULACIÓN', 'fn': 'MODULATION', 'u': 2,
    'group': 'MEZCLA', 'color': '#7E9F4A', 'ink': '#1b1a18',
    'gf': 'M33 13 A3.2 3.2 0 1 1 32.99 13 Z',
    'gs': 'M5 25 C2 19 30 8 35 13 C38 19 10 30 5 25 Z M23 19 A4 4 0 1 1 22.99 19',
    'params': [
        knob('rate', 'RATE', 'Hz', 'log', [0.05, 0.2, 1, 4, 10], ['.05', '.2', '1', '4', '10'], 0.45),
        knob('depth', 'DEPTH', '%', 'lin', PCT, PCT_L, 0.6),
        knob('feedback', 'FEEDBACK', '%', 'lin', [-95, -50, 0, 50, 95], ['-95', '-50', '0', '+50', '+95'], 0.5),
        knob('mix', 'MIX', '%', 'lin', PCT, PCT_L, 0.5),
        knob('manual', 'MANUAL', '%', 'lin', PCT, PCT_L, 0.5),
        knob('spread', 'SPREAD', '°', 'lin', [0, 45, 90, 135, 180], ['0', '45', '90', '135', '180'], 0.5),
        knob('shape', 'SHAPE', '%', 'lin', PCT, ['SIN', '', 'TRI', '', 'SQR'], 0.0),
        knob('output', 'OUTPUT', 'dB', 'lin', G12, G12_L, 0.5),
        sel('meter', 'METER', ['IN', 'OUT'], 1),
        sel('type', 'TYPE', ['PHASER', 'FLANGER', 'TREMOLO'], 0),
        tog('sync', 'SYNC', False),
        tog('stages', '8 STAGE', False),
        tog('harm', 'HARMONIC', False),
        tog('wet', 'WET', False),
        tog('power', 'POWER', True),
        METER_MODE,
    ],
}
d['racks'] += [parallax, orbit]
path.write_text(json.dumps(d, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
print('ok', len(d['racks']), 'racks')
