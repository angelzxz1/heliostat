"""Plantillas de Vega VG-2, Quasar QR-2 (2U) y Sirius SR-1 (1U) a partir de las del prototipo.

    Vega VG-2    <- Orbit / Corona  (selector de 3 posiciones VOICE / DROP / ROBOT, 4 + 4 perillas)
    Quasar QR-2  <- Orbit / Corona  (selector ENV / AUTO / PEDAL; el medidor muestra FREQ / OUT)
    Sirius SR-1  <- Twilight        (selector de 3 posiciones EVEN / MIX / ODD, 5 perillas)

Solo cambian los textos impresos; los archivos del prototipo no se tocan.
Correr despues de make-image-mod-templates.py (Orbit.dc.html sale de ahi).

    python scripts/make-pitch-filter-templates.py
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


SEL_L = 'left: -6px; top: 46px; font-size: 13px; font-weight: 600; letter-spacing: 0.04em; color: #E2DED4">PHASER<'
SEL_T = 'left: 41px; top: 0px; font-size: 13px; font-weight: 600; letter-spacing: 0.12em; color: #E2DED4">FLANGER<'
SEL_R = 'left: 82px; top: 46px; font-size: 13px; font-weight: 600; letter-spacing: 0.04em; color: #E2DED4">TREMOLO<'
sel_l = lambda left, word: f'left: {left}px; top: 46px; font-size: 13px; font-weight: 600; letter-spacing: 0.08em; color: #E2DED4">{word}<'
sel_r = lambda left, word: f'left: {left}px; top: 46px; font-size: 13px; font-weight: 600; letter-spacing: 0.08em; color: #E2DED4">{word}<'

make('Orbit.dc.html', 'Vega.dc.html', [
    ('>Orbit<', '>Vega<', 1),
    ('>MODULATION<', '>HARMONIZER<', 1),
    ('>MODEL OB-2<', '>MODEL VG-2<', 1),
    ('Modulation type selector set to', 'Engine mode selector set to', 1),
    ('>TYPE<', '>MODE<', 1),
    (SEL_L, sel_l(-2, 'VOICE'), 1),
    (SEL_T, SEL_T.replace('41px', '47px').replace('FLANGER', 'DROP'), 1),
    (SEL_R, sel_r(84, 'ROBOT'), 1),
])
make('Orbit.dc.html', 'Quasar.dc.html', [
    ('>Orbit<', '>Quasar<', 1),
    ('>MODULATION<', '>ENVELOPE FILTER<', 1),
    ('>MODEL OB-2<', '>MODEL QR-2<', 1),
    ('Modulation type selector set to', 'Filter mode selector set to', 1),
    ('>TYPE<', '>MODE<', 1),
    (SEL_L, sel_l(4, 'ENV'), 1),
    (SEL_T, SEL_T.replace('41px', '47px').replace('FLANGER', 'AUTO'), 1),
    (SEL_R, sel_r(86, 'PEDAL'), 1),
    ('>IN<', '>FREQ<', 1),
])
make('Twilight.dc.html', 'Sirius.dc.html', [
    ('>Twilight<', '>Sirius<', 1),
    ('>TAPE DELAY<', '>EXCITER<', 1),
    ('>MODEL TW-1<', '>MODEL SR-1<', 1),
    ('Note division selector set to', 'Harmonics mode selector set to', 1),
    ('>DIV<', '>TYPE<', 1),
    ('>1/4<', '>EVEN<', 1),
    ('>1/8<', '>MIX<', 1),
    ('>1/8D<', '>ODD<', 1),
])
print('ok')
