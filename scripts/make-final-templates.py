"""Plantillas de Nova, Gemini, Vulcan, Umbra y Nimbus a partir de las del prototipo.

    Nova NV-1    <- Zenith   (medidor de reduccion: cuanto se recorta; 3 perillas, 4 palancas)
    Gemini GM-2  <- Halo     (4 perillas, 4 palancas)
    Vulcan VL-1  <- Aurora   (selector de 4 posiciones: BOOST / OD / DIST / FUZZ)
    Umbra UM-1   <- Twilight (selector de 3 posiciones: BASS / GTR / HIGH)
    Nimbus NM-2  <- Solstice (2U: 6 perillas, selector GR / IN / OUT)

Solo cambian los textos impresos; los archivos del prototipo no se tocan.

    python scripts/make-final-templates.py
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


make('Zenith.dc.html', 'Nova.dc.html', [
    ('>Zenith<', '>Nova<', 1),
    ('>LIMITER<', '>CLIPPER<', 1),
    ('>MODEL ZL-1<', '>MODEL NV-1<', 1),
    ('>GAIN RED.<', '>CLIPPING<', 1),
    ('aria-label="Gain reduction meter"', 'aria-label="Clipping meter"', 1),
    ('aria-label="Digital gain reduction meter"', 'aria-label="Digital clipping meter"', 1),
])
make('Halo.dc.html', 'Gemini.dc.html', [
    ('>Halo<', '>Gemini<', 1),
    ('>UTILITY<', '>DOUBLER<', 1),
    ('>MODEL HL-1<', '>MODEL GM-2<', 1),
])
make('Aurora.dc.html', 'Vulcan.dc.html', [
    ('>Aurora<', '>Vulcan<', 1),
    ('>MODULATION<', '>DRIVE PEDAL<', 1),
    ('>MODEL AR-1<', '>MODEL VL-1<', 1),
    ('Modulation type selector set to', 'Drive type selector set to', 1),
    ('>CHO<', '>BOOST<', 1),
    ('>PHA<', '>OD<', 1),
    ('>FLG<', '>DIST<', 1),
    ('>TRM<', '>FUZZ<', 1),
])
make('Twilight.dc.html', 'Umbra.dc.html', [
    ('>Twilight<', '>Umbra<', 1),
    ('>TAPE DELAY<', '>OCTAVER<', 1),
    ('>MODEL TW-1<', '>MODEL UM-1<', 1),
    ('Note division selector set to', 'Range selector set to', 1),
    ('>DIV<', '>RANGE<', 1),
    ('>1/4<', '>BASS<', 1),
    ('>1/8<', '>GTR<', 1),
    ('>1/8D<', '>HIGH<', 1),
])
make('Main.dc.html', 'Nimbus.dc.html', [
    ('>Solstice<', '>Nimbus<', 1),
    ('>BUS COMPRESSOR<', '>RESTORATION<', 1),
    ('>MODEL SL-2<', '>MODEL NM-2<', 1),
])
print('ok')
