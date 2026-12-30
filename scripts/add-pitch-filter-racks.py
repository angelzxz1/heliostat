# Agrega a shared/racks.json Vega VG-2 (armonizador / cambiador de voz / drop de guitarra), Quasar QR-2
# (filtro de envolvente / auto-wah / wah) y Sirius SR-1 (excitador), y reparte TODOS los equipos
# en las categorias de la biblioteca (campo 'group').
# El orden de los parametros es el de automatizacion y coincide con los enums de C++
# (lo comprueba tests/TestMain.cpp).
import json, pathlib

path = pathlib.Path(__file__).resolve().parent.parent / 'shared' / 'racks.json'
d = json.loads(path.read_text(encoding='utf-8'))
NEW = ('vega', 'quasar', 'sirius')
d['racks'] = [r for r in d['racks'] if r['key'] not in NEW]

def knob(id, name, unit, law, scale, labels, pos):
    return {'id': id, 'name': name, 'kind': 'knob', 'unit': unit, 'law': law, 'scale': scale, 'labels': labels, 'def': pos}
def sel(id, name, options, i):
    return {'id': id, 'name': name, 'kind': 'sel', 'options': options, 'def': i}
def tog(id, name, on):
    return {'id': id, 'name': name, 'kind': 'toggle', 'def': on}
PCT = ([0, 25, 50, 75, 100], ['0', '25', '50', '75', '100'])
DB12 = ([-12, -6, 0, 6, 12], ['-12', '-6', '0', '+6', '+12'])
ST24 = ([-24, -12, 0, 12, 24], ['-24', '-12', '0', '+12', '+24'])
TAIL = [tog('power', 'POWER', True), sel('meter_mode', 'VU / LED', ['analog', 'digital'], 0)]

vega = {
    'key': 'vega', 'name': 'Vega', 'code': 'VG-2', 'type': 'ARMONIZADOR', 'fn': 'HARMONIZER', 'u': 2,
    'color': '#8C7BE0', 'ink': '#1b1a18',
    'gf': 'M20 4 L23.5 16.5 L36 20 L23.5 23.5 L20 36 L16.5 23.5 L4 20 L16.5 16.5 Z',
    'gs': 'M30 6 L33 9 M30 9 L33 6',
    'params': [
        knob('pitch', 'PITCH', 'st', 'lin', *ST24, 0.5),
        knob('formant', 'FORMANT', 'st', 'lin', [-12, -6, 0, 6, 12], ['-12', '-6', '0', '+6', '+12'], 0.5),
        knob('mix', 'MIX', '%', 'lin', *PCT, 1.0),
        knob('output', 'OUTPUT', 'dB', 'lin', *DB12, 0.5),
        knob('fine', 'FINE', 'ct', 'lin', [-50, -25, 0, 25, 50], ['-50', '-25', '0', '+25', '+50'], 0.5),
        knob('voice2', 'VOICE 2', 'st', 'lin', *ST24, 0.5 + 7 / 48),
        knob('level2', 'LEVEL 2', '%', 'lin', *PCT, 0.0),
        knob('glide', 'GLIDE', 'ms', 'lin', [0, 25, 100, 250, 1000], ['0', '25', '100', '250', '1k'], 0.25),
        sel('meter', 'METER', ['IN', 'OUT'], 1),
        sel('mode', 'MODE', ['VOICE', 'DROP', 'ROBOT'], 0),
        tog('keep', 'KEEP FORMANT', True),
        tog('hq', 'HQ', False),
        tog('wide', 'WIDE', False),
    ] + TAIL,
}
quasar = {
    'key': 'quasar', 'name': 'Quasar', 'code': 'QR-2', 'type': 'FILTRO / WAH', 'fn': 'ENVELOPE FILTER', 'u': 2,
    'color': '#9BBF3B', 'ink': '#1b1a18',
    'gf': 'M20 25 A4 4 0 1 1 19.99 25 Z',
    'gs': 'M4 30 C12 30 14 9 20 9 S28 30 36 30',
    'params': [
        knob('freq', 'FREQ', 'Hz', 'log', [200, 400, 800, 1600, 3200], ['200', '400', '800', '1.6k', '3.2k'], 0.25),
        knob('range', 'RANGE', 'oct', 'lin', [-4, -2, 0, 2, 4], ['-4', '-2', '0', '+2', '+4'], 0.75),
        knob('reso', 'RESO', '%', 'lin', *PCT, 0.6),
        knob('mix', 'MIX', '%', 'lin', *PCT, 1.0),
        knob('sens', 'SENS', 'dB', 'lin', [0, 9, 18, 27, 36], ['0', '9', '18', '27', '36'], 0.5),
        knob('speed', 'SPEED', '%', 'lin', *PCT, 0.5),
        knob('rate', 'RATE', 'Hz', 'log', [0.05, 0.2, 1, 4, 10], ['.05', '.2', '1', '4', '10'], 0.6),
        knob('output', 'OUTPUT', 'dB', 'lin', *DB12, 0.5),
        sel('meter', 'METER', ['FREQ', 'OUT'], 0),
        sel('mode', 'MODE', ['ENV', 'AUTO', 'PEDAL'], 0),
        tog('sync', 'SYNC', False),
        tog('lp', 'LOW PASS', False),
        tog('stereo', 'STEREO', False),
    ] + TAIL,
}
sirius = {
    'key': 'sirius', 'name': 'Sirius', 'code': 'SR-1', 'type': 'EXCITADOR', 'fn': 'EXCITER', 'u': 1,
    'color': '#E8D27A', 'ink': '#1b1a18',
    'gf': 'M20 14 A6 6 0 1 1 19.99 14 Z',
    'gs': 'M20 3 V7 M20 21 V37 M8 14 H12 M28 14 H32 M11.5 5.5 L14 8 M28.5 5.5 L26 8 M12 30 H28 M15 35 H25',
    'params': [
        knob('tune', 'TUNE', 'Hz', 'log', [1000, 1700, 3000, 5000, 8000], ['1k', '1.7k', '3k', '5k', '8k'], 0.5),
        knob('drive', 'DRIVE', '%', 'lin', *PCT, 0.5),
        knob('amount', 'AMOUNT', '%', 'lin', *PCT, 0.35),
        knob('bass', 'BASS', '%', 'lin', *PCT, 0.0),
        knob('output', 'OUTPUT', 'dB', 'lin', *DB12, 0.5),
        sel('mode', 'TYPE', ['EVEN', 'MIX', 'ODD'], 1),
        tog('listen', 'LISTEN', False),
        tog('low', 'LOW', False),
        tog('air', 'AIR', False),
    ] + TAIL,
}
d['racks'] += [vega, quasar, sirius]

# Categorias de la biblioteca (en este orden en la barra lateral; ver ui/src/host.ts)
CATS = {
    'DINÁMICA': ['solstice', 'zenith', 'nebula', 'comet', 'nova', 'eclipse', 'dusk'],
    'EQ Y FILTROS': ['horizon', 'pulsar', 'quasar'],
    'SATURACIÓN Y REALCE': ['ember', 'sirius'],
    'AMPS Y DRIVE': ['flare', 'vulcan'],
    'MODULACIÓN': ['aurora', 'orbit', 'gemini'],
    'REVERB Y DELAY': ['corona', 'twilight'],
    'AFINACIÓN Y VOZ': ['lyra', 'vega', 'umbra', 'meridian'],
    'UTILIDADES': ['nimbus', 'parallax', 'halo', 'lumen'],
}
where = {k: c for c, ks in CATS.items() for k in ks}
keys = [r['key'] for r in d['racks']]
assert sorted(keys) == sorted(where), set(keys) ^ set(where)
for r in d['racks']:
    r['group'] = where[r['key']]
    # 'group' va despues de 'u' en el JSON, como en los demas equipos
order = ['key', 'name', 'code', 'type', 'fn', 'u', 'group']
d['racks'] = [{**{k: r[k] for k in order}, **{k: v for k, v in r.items() if k not in order}} for r in d['racks']]
path.write_text(json.dumps(d, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
print('ok', len(d['racks']), 'racks,', len(CATS), 'categorias')
