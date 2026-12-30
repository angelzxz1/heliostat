# Agrega a shared/racks.json Lyra LY-3: correccion de afinacion en tiempo real (3U, pantalla tactil).
# El orden de los parametros es el de automatizacion y coincide con el enum de
# source/racks/lyra/Lyra.h (lo comprueba tests/TestMain.cpp).
import json, pathlib

path = pathlib.Path(__file__).resolve().parent.parent / 'shared' / 'racks.json'
d = json.loads(path.read_text(encoding='utf-8'))
d['racks'] = [r for r in d['racks'] if r['key'] != 'lyra']

def knob(id, name, unit, law, scale, labels, pos):
    return {'id': id, 'name': name, 'kind': 'knob', 'unit': unit, 'law': law, 'scale': scale, 'labels': labels, 'def': pos}
def sel(id, name, options, i):
    return {'id': id, 'name': name, 'kind': 'sel', 'options': options, 'def': i}
def tog(id, name, on):
    return {'id': id, 'name': name, 'kind': 'toggle', 'def': on}

NOTES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B']
NOTE_IDS = ['n_c', 'n_cs', 'n_d', 'n_ds', 'n_e', 'n_f', 'n_fs', 'n_g', 'n_gs', 'n_a', 'n_as', 'n_b']

lyra = {
    'key': 'lyra', 'name': 'Lyra', 'code': 'LY-3', 'type': 'AFINACIÓN', 'fn': 'PITCH CORRECTION', 'u': 3,
    'group': 'MEZCLA', 'color': '#C77DD8', 'ink': '#1b1a18',
    'gf': 'M13 30 A4 4 0 1 1 12.99 30 Z M27 26 A4 4 0 1 1 26.99 26 Z',
    'gs': 'M17 30 V9 L31 5 V26',
    'params': [tog(i, 'NOTA ' + n, True) for i, n in zip(NOTE_IDS, NOTES)] + [
        knob('speed', 'RETUNE', 'ms', 'lin', [0, 10, 25, 75, 400], ['0', '10', '25', '75', '400'], 0.5),
        knob('humanize', 'HUMANIZE', '%', 'lin', [0, 25, 50, 75, 100], ['0', '25', '50', '75', '100'], 0.0),
        knob('flex', 'FLEX', 'ct', 'lin', [0, 10, 25, 50, 100], ['0', '10', '25', '50', '100'], 0.0),
        knob('amount', 'AMOUNT', '%', 'lin', [0, 25, 50, 75, 100], ['0', '25', '50', '75', '100'], 1.0),
        knob('transpose', 'TRANSPOSE', 'st', 'lin', [-12, -7, 0, 7, 12], ['-12', '-7', '0', '+7', '+12'], 0.5),
        knob('ref', 'A4 REF', 'Hz', 'lin', [430, 435, 440, 445, 450], ['430', '435', '440', '445', '450'], 0.5),
        knob('mix', 'MIX', '%', 'lin', [0, 25, 50, 75, 100], ['0', '25', '50', '75', '100'], 1.0),
        knob('output', 'OUTPUT', 'dB', 'lin', [-12, -6, 0, 6, 12], ['-12', '-6', '0', '+6', '+12'], 0.5),
        sel('range', 'RANGE', ['LOW', 'MID', 'HIGH'], 1),
        tog('power', 'POWER', True),
    ],
}
d['racks'].append(lyra)
path.write_text(json.dumps(d, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
print('ok', len(d['racks']), 'racks')
