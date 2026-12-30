"""Genera las plantillas 3U de Nebula NB-6, Pulsar PS-8 y Lyra LY-3 a partir de piezas del prototipo.

Las perillas, palancas, tornillos, orejas y la placa del nombre se copian tal cual de
ui/src/templates/Flare.dc.html (el aspecto sale del prototipo, DISENO.md); solo cambia la
disposicion: panel de 3U (1600x444) con una pantalla tactil en el centro.

    python scripts/make-touch-templates.py
"""
import pathlib, re

ROOT = pathlib.Path(__file__).resolve().parent.parent
TPL = ROOT / 'ui' / 'src' / 'templates'
src = (TPL / 'Flare.dc.html').read_text(encoding='utf-8')


def between(s, a, b, start=0):
    i = s.index(a, start)
    j = s.index(b, i + len(a))
    return s[i:j]


# --- piezas del prototipo ---------------------------------------------------------------------
head = src[:src.index('<x-dc>')]
rail = between(src, '<div aria-hidden="true" style="position: absolute; left: 92px', '\n\n<div style="position: absolute; left: 80px')
grain = between(src, '<svg aria-hidden="true" width="1600" height="296"', '\n\n<div aria-hidden="true" style="width: 64px')
ear = between(src, '<div aria-hidden="true" style="width: 64px', '\n\n<div style="position: relative; flex: 1')
badge_svg = between(src, '<svg width="62" height="40" viewBox="0 0 66 42"', '<h1')
power = between(src, '<button aria-label="Power"', '\n</div>\n\n<div aria-hidden="true" style="width: 1px')
big = between(src, '<sc-for list="{{bigKnobs}}"', '<sc-for list="{{smallKnobs}}"')
small = between(src, '<sc-for list="{{smallKnobs}}"', '\n</div>\n\n<div aria-hidden="true" style="width: 1px')
toggle = between(src, '<sc-for list="{{toggles}}"', '\n</div>\n</div>\n</div>\n</div>\n</x-dc>')

# 3U: las guias del rack y el grano cubren la altura entera; tornillos arriba y abajo del panel
H = 444
grain = grain.replace('height="296"', f'height="{H}"')
ear = ear.replace('top: 250px', f'top: {H - 46}px').replace('top: 249px', f'top: {H - 47}px')
assert ear.count(f'top: {H - 46}px') == 1


def knob_list(block, name, span):
    """sc-for de perillas con otro nombre de lista y el ancho de rejilla indicado."""
    block = block.replace('{{bigKnobs}}', '{{%s}}' % name).replace('{{smallKnobs}}', '{{%s}}' % name)
    block = re.sub(r'grid-column: span \d;\s*', '', block)
    return block.replace('<div style="display: flex; flex-direction: column; align-items: center',
                         f'<div style="grid-column: span {span}; display: flex; flex-direction: column; align-items: center', 1)


DIV = '<div aria-hidden="true" style="width: 1px; flex-shrink: 0; background: rgba(226,222,212,0.14)"></div>'


def build(name, fn, code, title, screen_w, rows):
    knobs = '\n'.join(
        f'<span style="grid-column: span 4; font-size: 11px; font-weight: 700; letter-spacing: 0.22em; color: #8f8676; margin-top: {mt}px">{{{{{label}}}}}</span>\n'
        + knob_list(big if kind == 'big' else small, lst, 2 if kind == 'big' else 1)
        for (label, lst, kind, mt) in rows)
    body = f'''<x-dc>
<div style="width: 1760px; height: 520px; position: relative; overflow: hidden; background: #0c0c0d; font-family: 'Barlow Condensed', sans-serif; color: #E2DED4">

{rail}

<div style="position: absolute; left: 80px; top: 38px; width: 1600px; height: {H}px; display: flex; border-radius: 3px; overflow: hidden; background: #1f1e1c; box-shadow: 0 1px 0 #000, 0 10px 22px rgba(0,0,0,0.55), inset 0 1px 0 rgba(255,255,255,0.07), inset 0 -1px 0 rgba(0,0,0,0.6)">
{grain}

{ear}


<div style="position: relative; flex: 1; display: flex; align-items: stretch; gap: 16px; padding: 24px 26px; box-sizing: border-box">

<div style="width: 150px; flex-shrink: 0; display: flex; flex-direction: column; justify-content: space-between">
<div style="display: flex; flex-direction: column; gap: 8px">
{badge_svg}<h1 style="margin: 0; font-family: 'Archivo', 'Helvetica Neue', Arial, sans-serif; font-style: italic; font-weight: 800; font-size: 38px; line-height: 1; letter-spacing: -1px; color: #ECE8DF">{name}</h1>
<div style="display: flex; flex-direction: column; gap: 2px">
<span style="font-size: 13px; font-weight: 600; letter-spacing: 0.22em; color: #B8B3A8">{fn}</span>
<span style="font-size: 13px; font-weight: 700; letter-spacing: 0.22em; color: {{{{accent}}}}">MODEL {code}</span>
</div>
</div>
<div style="display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); row-gap: 6px; justify-items: center">
{toggle}
</div>
{power}
</div>

{DIV}

<div data-screen="{title}" style="width: {screen_w}px; flex-shrink: 0; position: relative; border-radius: 7px; padding: 9px; box-sizing: border-box; background: linear-gradient(160deg, #2a2927, #141413); box-shadow: inset 0 1px 0 rgba(255,255,255,0.08), inset 0 -1px 0 rgba(0,0,0,0.7), 0 1px 2px rgba(0,0,0,0.6)">
<div data-screen-glass="1" style="position: relative; width: 100%; height: 100%; border-radius: 3px; overflow: hidden; background: #0a0d0e; box-shadow: inset 0 0 0 1px #000, inset 0 2px 10px rgba(0,0,0,0.9)"></div>
</div>

{DIV}

<div style="flex: 1; display: grid; grid-template-columns: repeat(4, minmax(0, 1fr)); row-gap: 0px; align-content: center; justify-items: center">
{knobs}
</div>
</div>
</div>
</div>
</x-dc>'''
    tail = '''
<script type="text/x-dc" data-dc-props='{"$preview":{"width":1760,"height":520}}'>
class Component extends DCLogic { renderVals() { return {}; } }
</script>
</body>
</html>
'''
    return head.replace('<title>Flare FL-2 amp modeler</title>', f'<title>{name} {code}</title>') + body + tail


rows_nebula = [('bandTitle', 'bandBig', 'big', 0), (None, 'bandSmall', 'small', 0), ('globalTitle', 'globalKnobs', 'small', 2)]
rows_pulsar = rows_nebula   # misma disposicion: banda elegida arriba, globales abajo


def render(name, fn, code, title, w, rows):
    html = build(name, fn, code, title, w, [(l or 'none', a, b, c) for (l, a, b, c) in rows])
    return html.replace('<span style="grid-column: span 4; font-size: 11px; font-weight: 700; letter-spacing: 0.22em; color: #8f8676; margin-top: 0px">{{none}}</span>\n', '')


(TPL / 'Nebula.dc.html').write_text(render('Nebula', 'MULTIBAND DYNAMICS', 'NB-6', 'nebula', 836, rows_nebula), encoding='utf-8')
(TPL / 'Pulsar.dc.html').write_text(render('Pulsar', 'DYNAMIC EQ', 'PS-8', 'pulsar', 836, rows_pulsar), encoding='utf-8')
# Lyra LY-3: correccion arriba (RETUNE / AMOUNT grandes, cuatro chicas), salida abajo
rows_lyra = [('corrTitle', 'corrBig', 'big', 0), (None, 'corrSmall', 'small', 0), ('outTitle', 'outKnobs', 'small', 2)]
(TPL / 'Lyra.dc.html').write_text(render('Lyra', 'PITCH CORRECTION', 'LY-3', 'lyra', 836, rows_lyra), encoding='utf-8')
print('ok')
