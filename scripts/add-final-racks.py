# Agrega a shared/racks.json los ultimos equipos de la lista de efectos que faltaban:
#   Nova NV-1    clipper (1U, MEZCLA)                 -> source/racks/nova/Nova.h
#   Gemini GM-2  doblador por desafinacion (1U)       -> source/racks/gemini/Gemini.h
#   Vulcan VL-1  pedal de saturacion (1U, GUITARRA)   -> source/racks/vulcan/Vulcan.h
#   Umbra UM-1   octavador (1U, GUITARRA)             -> source/racks/umbra/Umbra.h
#   Nimbus NM-2  reduccion de ruido y zumbido (2U)    -> source/racks/nimbus/Nimbus.h
# El orden de los parametros es el de automatizacion y coincide con los enums de C++
# (lo comprueba tests/TestMain.cpp).
import json, pathlib

path = pathlib.Path(__file__).resolve().parent.parent / 'shared' / 'racks.json'
d = json.loads(path.read_text(encoding='utf-8'))
KEYS = ('nova', 'gemini', 'vulcan', 'umbra', 'nimbus')
d['racks'] = [r for r in d['racks'] if r['key'] not in KEYS]

def knob(id, name, unit, law, scale, labels, pos, ends=None):
    k = {'id': id, 'name': name, 'kind': 'knob', 'unit': unit, 'law': law, 'scale': scale, 'labels': labels, 'def': pos}
    if ends: k['ends'] = ends
    return k
def sel(id, name, options, i):
    return {'id': id, 'name': name, 'kind': 'sel', 'options': options, 'def': i}
def tog(id, name, on):
    return {'id': id, 'name': name, 'kind': 'toggle', 'def': on}
METER_MODE = sel('meter_mode', 'VU / LED', ['analog', 'digital'], 0)
POWER = tog('power', 'POWER', True)
PCT = [0, 25, 50, 75, 100]
PCT_L = ['0', '25', '50', '75', '100']
G12 = [-12, -6, 0, 6, 12]
G12_L = ['-12', '-6', '0', '+6', '+12']

def rack(key, name, code, type_, fn, u, group, color, gf, gs, params):
    return {'key': key, 'name': name, 'code': code, 'type': type_, 'fn': fn, 'u': u, 'group': group,
            'color': color, 'ink': '#1b1a18', 'gf': gf, 'gs': gs, 'params': params + [POWER, METER_MODE]}

nova = rack('nova', 'Nova', 'NV-1', 'CLIPPER', 'CLIPPER', 1, 'MEZCLA', '#E3C04E',
    'M20 6 L23 17 L34 20 L23 23 L20 34 L17 23 L6 20 L17 17 Z', 'M6 6 L11 11 M34 6 L29 11 M6 34 L11 29 M34 34 L29 29', [
        knob('input', 'INPUT', 'dB', 'lin', [0, 3, 6, 12, 18], ['0', '3', '6', '12', '18'], 0.0),
        knob('ceiling', 'CEILING', 'dBFS', 'lin', [-12, -6, -3, -1, 0], ['-12', '-6', '-3', '-1', '0'], 0.875),
        knob('soft', 'SOFT', '%', 'lin', PCT, ['HARD', '25', '50', '75', 'SOFT'], 0.3),
        tog('overs', 'OVERS', True),
        tog('link', 'LINK', True),
        tog('match', 'MATCH', False),
        tog('delta', 'DELTA', False),
    ])
gemini = rack('gemini', 'Gemini', 'GM-2', 'DOBLADOR', 'DOUBLER', 1, 'MEZCLA', '#D98BB5',
    'M14 8 A6 6 0 1 1 13.99 8 Z M26 8 A6 6 0 1 1 25.99 8 Z', 'M14 14 V34 M26 14 V34 M8 22 H32', [
        knob('detune', 'DETUNE', 'ct', 'lin', [0, 5, 10, 20, 30], ['0', '5', '10', '20', '30'], 0.5),
        knob('delay', 'DELAY', 'ms', 'lin', [0, 10, 20, 30, 40], ['0', '10', '20', '30', '40'], 0.4),
        knob('width', 'WIDTH', '%', 'lin', PCT, PCT_L, 0.8),
        knob('mix', 'MIX', '%', 'lin', PCT, PCT_L, 0.5),
        tog('voices4', '4 VOICE', False),
        tog('hpf', 'HPF', True),
        tog('human', 'HUMAN', True),
        tog('wet', 'WET', False),
    ])
vulcan = rack('vulcan', 'Vulcan', 'VL-1', 'DRIVE', 'DRIVE PEDAL', 1, 'GUITARRA', '#E0662A',
    'M8 33 L16 18 L20 24 L25 12 L32 33 Z', 'M25 12 L27 6 M25 12 L30 9 M25 12 L22 7', [
        knob('drive', 'DRIVE', '%', 'lin', PCT, PCT_L, 0.5),
        knob('tone', 'TONE', '%', 'lin', PCT, PCT_L, 0.5),
        knob('level', 'LEVEL', 'dB', 'lin', [-24, -12, 0, 6, 12], ['-24', '-12', '0', '+6', '+12'], 0.5),
        knob('bias', 'BIAS', '%', 'lin', PCT, PCT_L, 0.0),
        knob('mix', 'BLEND', '%', 'lin', PCT, PCT_L, 1.0),
        sel('type', 'TYPE', ['BOOST', 'OD', 'DIST', 'FUZZ'], 1),
        tog('tight', 'TIGHT', False),
        tog('mid', 'MID+', False),
        tog('bright', 'BRIGHT', False),
        tog('gate', 'GATE', False),
    ])
umbra = rack('umbra', 'Umbra', 'UM-1', 'OCTAVADOR', 'OCTAVER', 1, 'GUITARRA', '#5C5F99',
    'M20 6 A14 14 0 1 0 20 34 A10 14 0 1 1 20 6 Z', 'M6 36 H34', [
        knob('dry', 'DRY', '%', 'lin', PCT, PCT_L, 1.0),
        knob('sub1', 'OCT -1', '%', 'lin', PCT, PCT_L, 0.6),
        knob('sub2', 'OCT -2', '%', 'lin', PCT, PCT_L, 0.0),
        knob('up', 'OCT +1', '%', 'lin', PCT, PCT_L, 0.0),
        knob('tone', 'TONE', 'Hz', 'log', [200, 400, 800, 1600, 3200], ['200', '400', '800', '1.6k', '3.2k'], 0.5),
        sel('range', 'RANGE', ['BASS', 'GTR', 'HIGH'], 1),
        tog('gate', 'GATE', True),
        tog('square', 'SQUARE', False),
    ])
nimbus = rack('nimbus', 'Nimbus', 'NM-2', 'REPARACIÓN', 'RESTORATION', 2, 'UTILIDADES', '#A9B7C6',
    'M10 28 A6 6 0 0 1 12 16 A9 9 0 0 1 29 15 A7 7 0 0 1 30 28 Z', 'M8 33 H32', [
        knob('reduction', 'REDUCTION', 'dB', 'lin', [0, 6, 12, 20, 30], ['0', '6', '12', '20', '30'], 0.5),
        knob('sens', 'SENS', 'dB', 'lin', [-6, 0, 6, 12, 18], ['-6', '0', '+6', '+12', '+18'], 0.5),
        knob('smooth', 'SMOOTH', '%', 'lin', PCT, PCT_L, 0.5),
        knob('hum', 'HUM', 'dB', 'lin', [0, 10, 20, 30, 40], ['OFF', '10', '20', '30', '40'], 0.0),
        knob('harmonics', 'HARMONICS', '', 'step', [1, 2, 4, 6, 8], ['1', '2', '4', '6', '8'], 0.5),
        knob('output', 'OUTPUT', 'dB', 'lin', G12, G12_L, 0.5),
        sel('meter', 'METER', ['GR', 'IN', 'OUT'], 0),
        tog('freeze', 'FREEZE', False),
        tog('hz60', '60 HZ', False),
        tog('delta', 'DELTA', False),
        tog('lowcut', 'LO CUT', False),
    ])
d['racks'] += [nova, gemini, vulcan, umbra, nimbus]
path.write_text(json.dumps(d, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
print('ok', len(d['racks']), 'racks')
