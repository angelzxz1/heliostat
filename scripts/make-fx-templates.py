"""Plantillas de Ember EM-2 (2U) y Comet CM-1 (1U) a partir de las del prototipo.

Ember usa la disposicion de Corona (medidor estereo, selector de 3 posiciones, 4 + 4 perillas,
palancas) y Comet la de Dusk (medidor de 1U, selector de 2 posiciones, 4 perillas, palancas).
Solo cambian los textos impresos en el panel; los archivos del prototipo no se tocan.

    python scripts/make-fx-templates.py
"""
import pathlib

TPL = pathlib.Path(__file__).resolve().parent.parent / 'ui' / 'src' / 'templates'


def make(src, dst, swaps):
    s = (TPL / src).read_text(encoding='utf-8')
    for a, b, count in swaps:
        n = s.count(a)
        assert n == count, f'{src}: "{a}" aparece {n} veces (se esperaban {count})'
        s = s.replace(a, b)
    (TPL / dst).write_text(s, encoding='utf-8')


make('Corona.dc.html', 'Ember.dc.html', [
    ('>Corona<', '>Ember<', 1),
    ('>STUDIO REVERB<', '>TAPE &amp; SATURATION<', 1),
    ('>MODEL CR-2<', '>MODEL EM-2<', 1),
    ('Reverb type selector set to', 'Saturation type selector set to', 1),
    ('>ROOM<', '>TAPE<', 1),
    ('>PLATE<', '>TUBE<', 1),
    ('>HALL<', '>IRON<', 1),
])
make('Dusk.dc.html', 'Comet.dc.html', [
    ('>Dusk<', '>Comet<', 1),
    ('>DE-ESSER<', '>TRANSIENT SHAPER<', 1),
    ('>MODEL DS-1<', '>MODEL CM-1<', 1),
    ('Band selector set to', 'Speed selector set to', 1),
    ('>BAND<', '>SPEED<', 1),
    ('>WIDE<', '>FAST<', 1),
    ('>SPLIT<', '>SLOW<', 1),
    ('>GAIN RED.<', '>TRANSIENT<', 1),
    ('>GR dB<', '>&#916; dB<', 1),
    ('Gain reduction meter', 'Transient change meter', 1),
    ('Digital gain reduction meter', 'Digital transient change meter', 1),
])
print('ok')
