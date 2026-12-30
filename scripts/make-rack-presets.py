# Genera shared/rackpresets.json: presets de fabrica por equipo, en unidades reales (igual que el estado).
# Valida cada valor contra shared/racks.json (id existente, dentro de la escala, opcion valida).
import json, pathlib

root = pathlib.Path(__file__).resolve().parent.parent
specs = {r['key']: r for r in json.loads((root / 'shared' / 'racks.json').read_text(encoding='utf-8'))['racks']}

_NOTE_IDS = ['n_c', 'n_cs', 'n_d', 'n_ds', 'n_e', 'n_f', 'n_fs', 'n_g', 'n_gs', 'n_a', 'n_as', 'n_b']
_NAMES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B']
_SCALES = {'CROMATICA': range(12), 'MAYOR': [0, 2, 4, 5, 7, 9, 11], 'MENOR': [0, 2, 3, 5, 7, 8, 10]}
def notes(key, scale):
    """Interruptores de nota de Lyra para una tonalidad y escala."""
    k = _NAMES.index(key)
    on = {(k + i) % 12 for i in _SCALES[scale]}
    return {nid: (i in on) for i, nid in enumerate(_NOTE_IDS)}

P = {
 'solstice': [
  ('GLUE DE BUS', dict(threshold=-18, ratio=2, attack=10, release=300, makeup=2, mix=100, hpf=True, auto=True)),
  ('BOMBO Y CAJA', dict(threshold=-20, ratio=4, attack=30, release=100, makeup=6, mix=100, hpf=False)),
  ('PARALELO NY', dict(threshold=-30, ratio=8, attack=1, release=100, makeup=12, mix=40)),
  ('VOZ SUAVE', dict(threshold=-22, ratio=4, attack=3, release=300, makeup=6, mix=100, hpf=True)),
  ('MASTER SUTIL', dict(threshold=-12, ratio=1.5, attack=30, release=600, makeup=1, mix=100, auto=True)),
 ],
 'zenith': [
  ('TRANSPARENTE', dict(input=3, ceiling=-1, release=100, true_pk=True, auto=True)),
  ('STREAMING -1 dBTP', dict(input=6, ceiling=-1, release=50, true_pk=True)),
  ('ALTO VOLUMEN', dict(input=12, ceiling=-0.3, release=10, true_pk=True)),
  ('SEGURIDAD', dict(input=0, ceiling=-0.5, release=300, true_pk=True)),
 ],
 'horizon': [
  ('VOZ PRESENTE', dict(hpf=100, lpf='OFF', low_gain=0, lomid_gain=-3, lomid_freq=400, lomid_q=False, himid_gain=3, himid_freq=3200, high_gain=4, high_freq=12000, high_shape=True)),
  ('BOMBO', dict(hpf=30, lpf='OFF', low_gain=5, low_freq=60, low_shape=False, lomid_gain=-6, lomid_freq=400, himid_gain=4, himid_freq=3200, high_gain=0)),
  ('BRILLO DE MEZCLA', dict(hpf='OFF', lpf='OFF', low_gain=1, low_freq=60, lomid_gain=0, himid_gain=0, high_gain=3, high_freq=12000, high_shape=True)),
  ('GUITARRA LIMPIA', dict(hpf=100, lpf=10000, low_gain=0, lomid_gain=-3, lomid_freq=400, himid_gain=2, himid_freq=1600, high_gain=0)),
 ],
 'corona': [
  ('SALA PEQUEÑA', dict(type='ROOM', predelay=10, decay=0.6, size=30, mix=20, lo_cut=100, hi_cut=8000)),
  ('PLACA DE VOZ', dict(type='PLATE', predelay=40, decay=1.5, size=60, mix=25, lo_cut=200, hi_cut=8000, damp=45)),
  ('CATEDRAL', dict(type='HALL', predelay=60, decay=6, size=100, mix=35, damp=30, width=150)),
  ('AMBIENTE', dict(type='ROOM', predelay=0, decay=0.3, size=20, mix=15, lo_cut=200)),
 ],
 'twilight': [
  ('SLAPBACK', dict(sync=False, time=120, feedback=10, wow=10, tone=6000, mix=25, tape=True)),
  ('CORCHEA', dict(sync=True, div='1/8', feedback=35, mix=25, tone=6000)),
  ('CORCHEA CON PUNTILLO', dict(sync=True, div='1/8D', ppong=True, feedback=40, mix=30)),
  ('ECO DE CINTA', dict(sync=False, time=400, feedback=60, wow=45, tone=3000, tape=True, mix=30)),
 ],
 'eclipse': [
  ('BATERIA', dict(mode='GATE', threshold=-35, range=60, attack=0.5, hold=50, release=100)),
  ('RUIDO DE GUITARRA', dict(mode='GATE', threshold=-50, range=40, attack=1, hold=20, release=200)),
  ('EXPANSOR SUAVE', dict(mode='EXP', threshold=-45, range=15, attack=5, hold=50, release=300)),
  ('DUCKING', dict(mode='DUCK', threshold=-30, range=12, attack=5, hold=100, release=500)),
 ],
 'flare': [
  ('LIMPIO', dict(gain=2.5, master=5, bass=5, mid=5, treble=6, presence=5, bright=True, tight=False)),
  ('CRUNCH', dict(gain=6.5, master=4.5, bass=5.5, mid=4.5, treble=6, presence=5)),
  ('ALTA GANANCIA', dict(gain=9, master=4, bass=6, mid=4, treble=6.5, presence=6, tight=True, gate=True)),
  ('BLUES', dict(gain=5, master=5, bass=5, mid=6.5, treble=5, presence=4.5)),
 ],
 'meridian': [
  ('GUITARRA 440', dict(mode='GTR', cal=440)),
  ('BAJO', dict(mode='BASS', cal=440)),
  ('CROMATICO 442', dict(mode='CHR', cal=442)),
 ],
 'aurora': [
  ('CHORUS CLASICO', dict(type='CHO', rate=0.8, depth=50, feedback=10, mix=50)),
  ('PHASER LENTO', dict(type='PHA', rate=0.3, depth=70, feedback=40, mix=50)),
  ('FLANGER JET', dict(type='FLG', rate=0.2, depth=80, feedback=70, mix=50)),
  ('TREMOLO', dict(type='TRM', rate=5, depth=60, mix=100)),
 ],
 'halo': [
  ('MONO COMPATIBLE', dict(width=100, mono_bass=120)),
  ('ESTEREO ANCHO', dict(width=150, mono_bass=120)),
  ('MONO', dict(mono=True)),
  ('INVERTIR FASE L', dict(phase_l=True)),
 ],
 'lumen': [
  ('STREAMING -14', dict(target='-14', true_pk=True)),
  ('PODCAST -16', dict(target='-16', true_pk=True)),
  ('BROADCAST -23', dict(target='-23', true_pk=True)),
 ],
 'dusk': [
  ('VOZ', dict(freq=6000, threshold=-25, range=6, band='SPLIT')),
  ('VOZ AGUDA', dict(freq=8000, threshold=-28, range=8, band='SPLIT')),
  ('PLATILLOS', dict(freq=10000, threshold=-20, range=5, band='SPLIT')),
  ('SUAVE', dict(freq=6000, threshold=-20, range=3, band='WIDE')),
 ],
 'nebula': [
  ('MASTER SUAVE', dict(ratio=2, knee=9, auto=True,
      **{f'b{b}_{k}': v for b in range(1, 5) for k, v in dict(thresh=-24, range=-3, attack=30, release=400).items()})),
  ('CONTROL DE GRAVES', dict(ratio=3, xover1=150, b1_thresh=-30, b1_range=-8, b1_attack=30, b1_release=200,
      b2_range=0, b3_range=0, b4_range=0)),
  ('VOZ', dict(ratio=3, xover1=120, xover2=1500, xover3=6000, b1_thresh=-35, b1_range=-6, b2_thresh=-28, b2_range=-4,
      b3_range=0, b4_range=0, d2_on=True, d2_freq=6500, d2_q=2, d2_thresh=-35, d2_range=-6)),
  ('BATERIA PUNCH', dict(ratio=4, xover1=100, b1_thresh=-26, b1_range=-6, b1_attack=20, b1_release=80,
      b2_range=-3, b3_thresh=-30, b3_range=3, b3_attack=2, b3_release=60, b4_range=0)),
  ('DE-ESSER DINAMICO', dict(b1_range=0, b2_range=0, b3_range=0, b4_range=0,
      d1_on=True, d1_freq=6500, d1_q=2, d1_thresh=-35, d1_range=-8, d1_attack=1, d1_release=60)),
 ],
 'pulsar': [
  ('LIMPIEZA DE VOZ', dict(e1_on=True, e1_type='LOW CUT', e1_freq=90, e1_slope='24',
      e3_on=True, e3_type='BELL', e3_freq=300, e3_gain=-3, e3_q=1.2,
      e6_on=True, e6_type='BELL', e6_freq=3500, e6_gain=2, e6_q=1,
      e7_on=True, e7_type='BELL', e7_freq=7000, e7_gain=0, e7_q=4, e7_range=-6, e7_thresh=-35,
      e8_on=True, e8_type='HIGH SHELF', e8_freq=12000, e8_gain=2)),
  ('MASTER TONAL', dict(e1_on=True, e1_type='LOW CUT', e1_freq=25, e1_slope='48',
      e2_on=True, e2_type='LOW SHELF', e2_freq=90, e2_gain=1,
      e4_on=True, e4_type='BELL', e4_freq=250, e4_gain=-1.5, e4_q=0.7, e4_range=-3, e4_thresh=-30,
      e8_on=True, e8_type='HIGH SHELF', e8_freq=12000, e8_gain=1.5)),
  ('BOMBO', dict(e1_on=True, e1_type='LOW CUT', e1_freq=30, e1_slope='12',
      e2_on=True, e2_type='BELL', e2_freq=60, e2_gain=4, e2_q=1.4,
      e3_on=True, e3_type='BELL', e3_freq=350, e3_gain=-5, e3_q=2,
      e6_on=True, e6_type='BELL', e6_freq=4000, e6_gain=3, e6_q=1.5)),
  ('GUITARRA ELECTRICA', dict(e1_on=True, e1_type='LOW CUT', e1_freq=100, e1_slope='24',
      e3_on=True, e3_type='BELL', e3_freq=400, e3_gain=-2, e3_q=1,
      e5_on=True, e5_type='BELL', e5_freq=2500, e5_gain=2, e5_q=1.2, e5_range=-4, e5_thresh=-30,
      e7_on=True, e7_type='HIGH CUT', e7_freq=9000, e7_slope='12')),
  ('MID/SIDE ANCHO', dict(e1_on=True, e1_type='LOW CUT', e1_freq=120, e1_slope='24', e1_place='SIDE',
      e4_on=True, e4_type='BELL', e4_freq=300, e4_gain=-2, e4_q=0.8, e4_place='MID',
      e7_on=True, e7_type='HIGH SHELF', e7_freq=10000, e7_gain=3, e7_place='SIDE')),
 ],
 'ember': [
  ('CINTA SUAVE', dict(type='TAPE', drive=6, bump=2, hf=16000, wow=5, flutter=5)),
  ('CINTA CALIENTE', dict(type='TAPE', drive=14, bump=3, hf=12000, wow=10, flutter=10, tone=-1)),
  ('BUS DE BATERIA', dict(type='TAPE', drive=12, bump=2.5, hf=14000, wow=0, flutter=0, mix=70)),
  ('VALVULA VOZ', dict(type='TUBE', drive=8, tone=1)),
  ('TRANSFORMADOR BAJO', dict(type='IRON', drive=10, tone=-1)),
  ('LO-FI', dict(type='TAPE', drive=18, bump=4, hf=6000, wow=60, flutter=40, hiss=True, tone=-3)),
 ],
 'comet': [
  ('BOMBO CON PEGADA', dict(attack=60, sustain=-20, speed='FAST')),
  ('CAJA SECA', dict(attack=30, sustain=-60, speed='FAST')),
  ('ROOM ABIERTO', dict(attack=0, sustain=60, speed='SLOW')),
  ('GUITARRA ACUSTICA', dict(attack=35, sustain=-10, speed='SLOW', mix=70)),
  ('SUAVIZAR', dict(attack=-50, sustain=0, speed='FAST')),
 ],
 'parallax': [
  ('MASTER ANCHO', dict(mono_bass=120, width_lm=105, width_hm=120, width_hi=130)),
  ('BAJO EN MONO', dict(mono_bass=200)),
  ('CHEQUEO MONO', dict(width_lo=0, width_lm=0, width_hm=0, width_hi=0)),
  ('SINTE ANCHO', dict(mono_bass=150, width_hm=140, width_hi=150, space=60)),
  ('GUITARRA DOBLADA', dict(mono_bass=120, space=80, width_hi=120)),
  ('OVERHEADS CENTRADOS', dict(width_lo=60, width_lm=85, width_hi=110)),
 ],
 # con SYNC, RATE elige la division por zonas: 0.72 Hz cae en 1/4 y 1.4 Hz en 1/8
 'orbit': [
  ('PHASER LENTO', dict(type='PHASER', rate=0.3, depth=70, feedback=40, manual=45, spread=90)),
  ('PHASER 8 ETAPAS', dict(type='PHASER', stages=True, rate=0.6, depth=80, feedback=60, manual=50)),
  ('FLANGER JET', dict(type='FLANGER', rate=0.12, depth=80, feedback=70, manual=10)),
  ('FLANGER NEGATIVO', dict(type='FLANGER', rate=0.25, depth=60, feedback=-70, manual=20)),
  ('TREMOLO VINTAGE', dict(type='TREMOLO', rate=5, depth=60, shape=30, spread=0, mix=100)),
  ('TREMOLO ARMONICO', dict(type='TREMOLO', harm=True, rate=4, depth=70, manual=40, spread=0, mix=100)),
  ('AUTO-PAN 1/8', dict(type='TREMOLO', sync=True, rate=1.4, depth=80, shape=20, spread=180, mix=100)),
 ],
 'lyra': [
  ('NATURAL', dict(speed=60, humanize=50, flex=10, **notes('C', 'CROMATICA'))),
  ('RAPIDO', dict(speed=12, humanize=20, **notes('C', 'CROMATICA'))),
  ('ROBOT', dict(speed=0, humanize=0, **notes('C', 'CROMATICA'))),
  ('DO MAYOR', dict(speed=25, humanize=30, **notes('C', 'MAYOR'))),
  ('LA MENOR', dict(speed=25, humanize=30, **notes('A', 'MENOR'))),
  ('SOL MAYOR SUAVE', dict(speed=75, humanize=60, flex=20, amount=80, **notes('G', 'MAYOR'))),
  ('VOZ GRAVE (-12)', dict(speed=40, transpose=-12, **notes('C', 'CROMATICA'))),
 ],
 # Vega: DROP para guitarra y bajo (polifonico, 12 ms); VOICE para voces (conserva los formantes)
 'vega': [
  ('DROP -1 (MEDIO TONO)', dict(mode='DROP', pitch=-1, mix=100)),
  ('DROP -2 (D STANDARD)', dict(mode='DROP', pitch=-2, mix=100)),
  ('DROP -5 (B STANDARD)', dict(mode='DROP', pitch=-5, mix=100)),
  ('OCTAVA ABAJO', dict(mode='DROP', pitch=-12, mix=50)),
  ('12 CUERDAS', dict(mode='DROP', pitch=0, voice2=12, level2=60, mix=100)),
  ('WHAMMY OCTAVA', dict(mode='DROP', pitch=12, glide=250, mix=100)),
  ('VOZ GRAVE', dict(mode='VOICE', pitch=-5, formant=-3)),
  ('VOZ AGUDA', dict(mode='VOICE', pitch=5, formant=3)),
  ('ARDILLA', dict(mode='VOICE', pitch=12, keep=False)),
  ('GIGANTE', dict(mode='VOICE', pitch=-12, keep=False)),
  ('ROBOT', dict(mode='ROBOT', pitch=0)),
  ('ARMONIA 3RA + 5TA', dict(mode='VOICE', pitch=4, voice2=7, level2=100, mix=60)),
  ('VOZ DOBLADA', dict(mode='VOICE', wide=True, mix=50)),
 ],
 'quasar': [
  ('WAH CLASICO', dict(mode='PEDAL', freq=800, reso=60)),
  ('AUTO-WAH FUNK', dict(mode='ENV', freq=300, range=2.5, reso=70, sens=18, speed=70)),
  ('ENVELOPE DE BAJO', dict(mode='ENV', lp=True, freq=200, range=3, reso=55, speed=50)),
  ('ENV HACIA ABAJO', dict(mode='ENV', freq=1600, range=-2, reso=60)),
  ('VOZ QUE HABLA', dict(mode='ENV', freq=500, range=1.5, reso=85, speed=80)),
  ('AUTO-WAH 1/8', dict(mode='AUTO', sync=True, rate=1.4, freq=400, range=2, reso=65)),
  ('BARRIDO LENTO', dict(mode='AUTO', lp=True, rate=0.2, freq=300, range=3, reso=50, stereo=True)),
 ],
 'sirius': [
  ('BRILLO SUAVE', dict(mode='MIX', tune=5000, drive=40, amount=25)),
  ('VOZ PRESENTE', dict(mode='EVEN', tune=3000, drive=50, amount=40, air=True)),
  ('GUITARRA ACUSTICA', dict(mode='MIX', tune=3000, drive=45, amount=35)),
  ('AIRE DE MASTER', dict(mode='EVEN', tune=8000, drive=30, amount=20, air=True)),
  ('FILO', dict(mode='ODD', tune=2000, drive=70, amount=35)),
  ('BAJO GORDO', dict(amount=0, bass=60)),
  ('BAJO EN PARLANTES CHICOS', dict(amount=0, bass=85, low=True)),
 ],
 'nova': [
  ('MASTER TRANSPARENTE', dict(input=2, ceiling=-0.3, soft=40)),
  ('MASTER FUERTE', dict(input=6, ceiling=-0.3, soft=20)),
  ('BATERIA', dict(input=6, ceiling=-1, soft=0, link=False)),
  ('SATURACION SUAVE', dict(input=9, ceiling=-3, soft=100, match=True)),
 ],
 'gemini': [
  ('DOBLE VOZ', dict(detune=8, delay=12, width=80, mix=35)),
  ('CORO ANCHO', dict(detune=15, delay=20, width=100, mix=45, voices4=True)),
  ('GUITARRA DOBLADA', dict(detune=6, delay=25, width=100, mix=50)),
  ('DESAFINADO LO-FI', dict(detune=30, delay=5, width=60, mix=50, human=True)),
 ],
 'vulcan': [
  ('EMPUJE LIMPIO', dict(type='BOOST', drive=40, tone=60, level=0)),
  ('OVERDRIVE BLUES', dict(type='OD', drive=45, tone=55, level=0, mid=True)),
  ('CRUNCH', dict(type='OD', drive=75, tone=50, tight=True)),
  ('DISTORSION METAL', dict(type='DIST', drive=80, tone=45, tight=True, gate=True)),
  ('FUZZ CLASICO', dict(type='FUZZ', drive=70, tone=40)),
  ('FUZZ GASTADO', dict(type='FUZZ', drive=60, tone=35, bias=70)),
 ],
 'umbra': [
  ('OCTAVA ABAJO', dict(dry=100, sub1=70, sub2=0, up=0)),
  ('BAJO SINTE', dict(dry=30, sub1=80, sub2=40, square=True, tone=600, range='BASS')),
  ('ORGANO', dict(dry=80, sub1=50, sub2=30, up=30, tone=1600)),
  ('OCTAVA ARRIBA', dict(dry=70, sub1=0, up=80, range='HIGH')),
 ],
 'nimbus': [
  ('RUIDO SUAVE', dict(reduction=8, sens=6, smooth=60)),
  ('RUIDO FUERTE', dict(reduction=20, sens=9, smooth=70)),
  ('ZUMBIDO 50 HZ', dict(reduction=0, hum=30, harmonics=4)),
  ('ZUMBIDO 60 HZ', dict(reduction=0, hum=30, harmonics=4, hz60=True)),
  ('LIMPIEZA DE DIALOGO', dict(reduction=12, sens=6, smooth=50, hum=20, harmonics=4, lowcut=True)),
 ],
}


def check(key, name, pid, v):
    spec = specs[key]
    p = next((q for q in spec['params'] if q['id'] == pid), None)
    assert p, f'{key}/{name}: parametro desconocido {pid}'
    if p['kind'] == 'toggle':
        assert isinstance(v, bool), f'{key}/{name}/{pid}: se esperaba booleano'
    elif p['kind'] == 'sel':
        assert str(v) in p['options'], f'{key}/{name}/{pid}: opcion {v} no existe en {p["options"]}'
    else:
        if isinstance(v, str):
            assert v == 'OFF' and p.get('ends') in ('offLow', 'offHigh'), f'{key}/{name}/{pid}: {v}'
        else:
            sc = [x for x in p['scale'] if x is not None]
            assert min(sc) - 1e-9 <= v <= max(sc) + 1e-9, f'{key}/{name}/{pid}: {v} fuera de {sc}'

out = {}
for key, lst in P.items():
    assert key in specs, key
    out[key] = []
    for name, prm in lst:
        for pid, v in prm.items(): check(key, name, pid, v)
        out[key].append({'name': name, 'params': prm})
missing = sorted(set(specs) - set(out))
assert not missing, f'faltan presets para {missing}'
(root / 'shared' / 'rackpresets.json').write_text(json.dumps(out, ensure_ascii=False, indent=1) + '\n', encoding='utf-8')
print('ok', sum(len(v) for v in out.values()), 'presets')
