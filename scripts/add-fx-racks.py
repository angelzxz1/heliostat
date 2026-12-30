# Agrega a shared/racks.json Ember EM-2 (cinta / saturacion, 2U) y Comet CM-1 (transientes, 1U).
# El orden de los parametros es el de automatizacion y coincide con los enums de
# source/racks/ember/Ember.h y source/racks/comet/Comet.h (lo comprueba tests/TestMain.cpp).
import json, pathlib

path = pathlib.Path(__file__).resolve().parent.parent / 'shared' / 'racks.json'
d = json.loads(path.read_text(encoding='utf-8'))
d['racks'] = [r for r in d['racks'] if r['key'] not in ('ember', 'comet')]

def knob(id, name, unit, law, scale, labels, pos):
    return {'id': id, 'name': name, 'kind': 'knob', 'unit': unit, 'law': law, 'scale': scale, 'labels': labels, 'def': pos}
def sel(id, name, options, i):
    return {'id': id, 'name': name, 'kind': 'sel', 'options': options, 'def': i}
def tog(id, name, on):
    return {'id': id, 'name': name, 'kind': 'toggle', 'def': on}
METER_MODE = sel('meter_mode', 'VU / LED', ['analog', 'digital'], 0)
PCT = [0, 25, 50, 75, 100]
PCT_L = ['0', '25', '50', '75', '100']
G12 = [-12, -6, 0, 6, 12]
G12_L = ['-12', '-6', '0', '+6', '+12']
BI = [-100, -50, 0, 50, 100]
BI_L = ['-100', '-50', '0', '+50', '+100']

ember = {
    'key': 'ember', 'name': 'Ember', 'code': 'EM-2', 'type': 'SATURACIÓN', 'fn': 'TAPE & SATURATION', 'u': 2,
    'group': 'MEZCLA', 'color': '#B7793F', 'ink': '#1b1a18',
    'gf': 'M20 5 C27 13 31 18 31 25 A11 11 0 0 1 9 25 C9 19 13 16 15 10 C17 14 18 16 20 17 C21 13 21 9 20 5 Z',
    'gs': 'M14 35 H26',
    'params': [
        knob('drive', 'DRIVE', 'dB', 'lin', [0, 6, 12, 18, 24], ['0', '6', '12', '18', '24'], 1 / 3),
        knob('tone', 'TONE', 'dB', 'lin', [-6, -3, 0, 3, 6], ['-6', '-3', '0', '+3', '+6'], 0.5),
        knob('output', 'OUTPUT', 'dB', 'lin', G12, G12_L, 0.5),
        knob('mix', 'MIX', '%', 'lin', PCT, PCT_L, 1.0),
        knob('bump', 'BUMP', 'dB', 'lin', [0, 1, 2, 3, 4], ['0', '1', '2', '3', '4'], 0.375),
        knob('hf', 'HF', 'Hz', 'log', [6000, 9000, 12000, 16000, 22000], ['6k', '9k', '12k', '16k', '22k'], 0.75),
        knob('wow', 'WOW', '%', 'lin', PCT, PCT_L, 0.1),
        knob('flutter', 'FLUTTER', '%', 'lin', PCT, PCT_L, 0.1),
        sel('meter', 'METER', ['IN', 'OUT'], 1),
        sel('type', 'TYPE', ['TAPE', 'TUBE', 'IRON'], 0),
        tog('auto', 'AUTO GAIN', True),
        tog('emph', 'EMPH', True),
        tog('hiss', 'HISS', False),
        tog('power', 'POWER', True),
        METER_MODE,
    ],
}
comet = {
    'key': 'comet', 'name': 'Comet', 'code': 'CM-1', 'type': 'TRANSIENTES', 'fn': 'TRANSIENT SHAPER', 'u': 1,
    'group': 'MEZCLA', 'color': '#5F8FA0', 'ink': '#1b1a18',
    'gf': 'M31 9 A5 5 0 1 1 30.99 9 Z',
    'gs': 'M6 33 L25 14 M6 25 L19 12 M14 35 L27 22',
    'params': [
        knob('attack', 'ATTACK', '%', 'lin', BI, BI_L, 0.5),
        knob('sustain', 'SUSTAIN', '%', 'lin', BI, BI_L, 0.5),
        knob('mix', 'MIX', '%', 'lin', PCT, PCT_L, 1.0),
        knob('output', 'OUTPUT', 'dB', 'lin', G12, G12_L, 0.5),
        sel('speed', 'SPEED', ['FAST', 'SLOW'], 0),
        tog('clip', 'CLIP', False),
        tog('diff', 'DIFF', False),
        tog('link', 'LINK', True),
        tog('power', 'POWER', True),
        METER_MODE,
    ],
}
d['racks'] += [ember, comet]
path.write_text(json.dumps(d, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
print('ok', len(d['racks']), 'racks')
