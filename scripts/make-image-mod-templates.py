"""Plantillas de Parallax PX-4 y Orbit OB-2 (2U) a partir de las del prototipo.

Parallax usa la disposicion de Horizon: las cuatro columnas de banda pasan a ser WIDTH + cruce,
HPF/LPF pasan a MONO BASS / BALANCE y EQ IN a SIDE. Orbit usa la de Corona (selector de tres
posiciones, 4 + 4 perillas, palancas). Solo cambian los textos impresos; los archivos del
prototipo no se tocan.

    python scripts/make-image-mod-templates.py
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


make('Horizon.dc.html', 'Parallax.dc.html', [
    ('>Horizon<', '>Parallax<', 1),
    ('>PARAMETRIC EQ<', '>STEREO IMAGER<', 1),
    ('>MODEL HZ-4<', '>MODEL PX-4<', 1),
    ('letter-spacing="1.2">OUTPUT<', 'letter-spacing="1.2">OUT · CORR<', 1),
    ('>OUT<', '>CORR<', 1),          # selector METER: IN / OUT -> OUT / CORR
    ('>IN<', '>OUT<', 1),
    ('>EQ IN<', '>SIDE<', 1),
    ('aria-label="EQ in"', 'aria-label="Side listen"', 1),
])
make('Corona.dc.html', 'Orbit.dc.html', [
    ('>Corona<', '>Orbit<', 1),
    ('>STUDIO REVERB<', '>MODULATION<', 1),
    ('>MODEL CR-2<', '>MODEL OB-2<', 1),
    ('Reverb type selector set to', 'Modulation type selector set to', 1),
    # las palabras son mas largas que ROOM / HALL: se corren un poco hacia afuera y se aprietan
    ('left: 0px; top: 46px; font-size: 13px; font-weight: 600; letter-spacing: 0.12em; color: #E2DED4">ROOM<', 'left: -6px; top: 46px; font-size: 13px; font-weight: 600; letter-spacing: 0.04em; color: #E2DED4">PHASER<', 1),
    ('>PLATE<', '>FLANGER<', 1),
    ('left: 88px; top: 46px; font-size: 13px; font-weight: 600; letter-spacing: 0.12em; color: #E2DED4">HALL<', 'left: 82px; top: 46px; font-size: 13px; font-weight: 600; letter-spacing: 0.04em; color: #E2DED4">TREMOLO<', 1),
])
print('ok')
