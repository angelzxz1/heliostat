// Prueba automatica de interaccion (solo con el backend simulado y ?selftest=1).
// Genera eventos de puntero sinteticos dentro de la pagina y escribe el resultado en <pre id="selftest">.
import { params } from './store';
import type { Host } from './host';
import { L, tr } from './i18n';

const wait = (ms: number) => new Promise((r) => setTimeout(r, ms));

function center(el: Element) { const r = el.getBoundingClientRect(); return { x: r.left + r.width / 2, y: r.top + r.height / 2 }; }
function fire(el: Element, type: string, x: number, y: number, extra: any = {}) {
  const Ctor: any = type.startsWith('pointer') ? PointerEvent : MouseEvent;
  el.dispatchEvent(new Ctor(type, { bubbles: true, cancelable: true, clientX: x, clientY: y, button: 0, pointerId: 1, ...extra }));
}
function click(el: Element) {
  const c = center(el);
  fire(el, 'pointerdown', c.x, c.y); fire(el, 'pointerup', c.x, c.y); fire(el, 'click', c.x, c.y);
}

export async function runSelfTest(host: Host) {
  const pre = document.createElement('pre');
  pre.id = 'selftest';
  pre.style.cssText = 'position:fixed;left:0;top:0;z-index:999;background:#000;color:#0f0;font:12px monospace;margin:0;padding:6px';
  document.body.appendChild(pre);
  const out: string[] = [];
  const push = out.push.bind(out);
  out.push = (...a: string[]) => { const n = push(...a); pre.textContent = out.join('\n'); return n; };
  out.push('START');
  try { await steps(host, out); } catch (e: any) { out.push('ERROR ' + (e?.stack ?? e)); }
  out.push('END');
}

async function steps(host: Host, out: string[]) {
  const settle = async () => { await wait(5); host.flush(); await wait(5); host.flush(); };
  const ok = (name: string, cond: boolean, info = '') => out.push(`${cond ? 'PASS' : 'FAIL'} ${name}${info ? ' — ' + info : ''}`);
  const $ = (s: string) => document.querySelector(s);
  await wait(400); host.flush();
  const barText = () => document.body.innerText;

  // 1. seleccionar un cuadro
  const tiles = Array.from(document.querySelectorAll('[data-tile]'));
  const reverb = tiles.find((t) => (t.textContent ?? '').includes('REVERB'))!;
  click(reverb); await settle();
  ok('clic en cuadro selecciona', host.state!.sel?.seg === 'a' && host.state!.sel?.i === 1, barText().slice(0, 200).replace(/\n/g, ' | '));

  // 2. arrastre vertical de una perilla
  const pool = host.state!.segs.a[1].pool;
  const decayIdx = 1;
  const before = params.get(pool, decayIdx);
  const knobs = Array.from(document.querySelectorAll('[data-host="bay"] *')).filter((k) => (k as any).__ctl?.deg !== undefined);
  const decay = knobs.find((k) => (k as any).__ctl?.ctl === 'decay')!;
  if (!decay) { out.push('knobs: ' + knobs.map((k) => (k as any).__ctl?.ctl).join(',') + ' / kind=knob: ' + document.querySelectorAll('[data-kind="knob"]').length + ' / bay html ' + (document.querySelector('[data-host="bay"]')?.innerHTML.length)); return; }
  const c = center(decay);
  fire(decay, 'pointerdown', c.x, c.y);
  for (let i = 1; i <= 10; i++) fire(decay, 'pointermove', c.x, c.y - i * 10);
  fire(decay, 'pointerup', c.x, c.y - 100);
  const after = params.get(pool, decayIdx);
  ok('arrastre de perilla 100 px = +0.5', Math.abs(after - Math.min(1, before + 0.5)) < 0.02, `${before.toFixed(2)} -> ${after.toFixed(2)}`);
  await settle();
  const deg = (decay.querySelector('[style*="rotate"]') as HTMLElement)?.getAttribute('style') ?? '';
  ok('la perilla gira con el valor', deg.includes(`rotate(${-135 + after * 270}deg)`));

  // 3. doble clic: valor por defecto
  fire(decay, 'dblclick', c.x, c.y);
  ok('doble clic vuelve al defecto', Math.abs(params.get(pool, decayIdx) - 0.55) < 1e-6);

  // 4. rueda
  decay.dispatchEvent(new WheelEvent('wheel', { bubbles: true, cancelable: true, deltaY: -100, clientX: c.x, clientY: c.y }));
  ok('rueda sube 1/100', Math.abs(params.get(pool, decayIdx) - 0.56) < 1e-6);

  // 5. toggle
  const freeze = Array.from(document.querySelectorAll('[data-host="bay"] button')).find((b) => (b.textContent ?? '').trim() === tr('FREEZE'))!;
  const fIdx = 11;
  const f0 = params.get(pool, fIdx);
  click(freeze); await settle();
  ok('toggle alterna', params.get(pool, fIdx) !== f0);

  // 6. selector: clic sobre el nombre HALL
  const hall = Array.from(document.querySelectorAll('[data-host="bay"] [data-opt]')).find((s) => (s.textContent ?? '').trim() === tr('HALL'))!;
  const hc = center(hall);
  fire(hall, 'pointerdown', hc.x, hc.y); fire(hall, 'pointerup', hc.x, hc.y);
  ok('selector: clic en el nombre elige', Math.abs(params.get(pool, 9) - 1) < 1e-6);
  await settle();
  const col = getComputedStyle(hall).color.replace(/\s/g, '');
  ok('selector: nombre activo en crema', col === 'rgb(238,234,226)', col);

  // 7. VU/LED
  const meterBtn = $(`[data-host="bay"] button[aria-label="${tr('Meter type: VU or LED')}"]`)!;
  click(meterBtn); await settle();
  ok('VU/LED cambia a digital', !!document.querySelector(`[data-host="bay"] [aria-label="${tr('Digital output meter')}"]`));

  // 8. biblioteca: clic inserta despues del seleccionado
  const n0 = host.state!.count;
  click($('[data-lib="halo"]')!); await settle();
  ok('clic en biblioteca inserta', host.state!.count === n0 + 1 && host.state!.segs.a[2]?.type === 'halo');

  // 9. arrastre desde la biblioteca al patchbay (entre ENTRADA 1 y 2)
  const lumen = $('[data-lib="lumen"]')!;
  const lc = center(lumen);
  const preTile = document.querySelectorAll('[data-tile]')[1];
  const pr = preTile.getBoundingClientRect();
  fire(lumen, 'pointerdown', lc.x, lc.y);
  window.dispatchEvent(new PointerEvent('pointermove', { clientX: lc.x + 40, clientY: lc.y, pointerId: 1 }));
  window.dispatchEvent(new PointerEvent('pointermove', { clientX: pr.left - 10, clientY: pr.top + pr.height / 2, pointerId: 1 }));
  const insVisible = (document.querySelector('.rs-ins') as HTMLElement)?.style.display === 'block';
  window.dispatchEvent(new PointerEvent('pointerup', { clientX: pr.left - 10, clientY: pr.top + pr.height / 2, pointerId: 1 }));
  await settle();
  ok('arrastre muestra el indicador de insercion', insVisible);
  ok('arrastre desde biblioteca inserta en el hueco', host.state!.segs.pre[1]?.type === 'lumen', host.state!.segs.pre.map((s) => s.type).join(','));

  // 10. mover un cuadro al camino B
  const zen = Array.from(document.querySelectorAll('[data-tile]')).find((t) => (t.textContent ?? '').includes(tr('LIMITADOR')))!;
  const zc = center(zen);
  const chorus = Array.from(document.querySelectorAll('[data-tile]')).find((t) => (t.textContent ?? '').includes('CHORUS'))!;
  const cr = chorus.getBoundingClientRect();
  fire(zen, 'pointerdown', zc.x, zc.y);
  window.dispatchEvent(new PointerEvent('pointermove', { clientX: zc.x - 30, clientY: zc.y, pointerId: 1 }));
  window.dispatchEvent(new PointerEvent('pointermove', { clientX: cr.left - 10, clientY: cr.top + cr.height / 2, pointerId: 1 }));
  window.dispatchEvent(new PointerEvent('pointerup', { clientX: cr.left - 10, clientY: cr.top + cr.height / 2, pointerId: 1 }));
  await settle();
  ok('arrastrar un cuadro lo mueve a otro camino', host.state!.segs.b[0]?.type === 'zenith', host.state!.segs.b.map((s) => s.type).join(','));

  // 11. menu contextual -> QUITAR
  const t2 = Array.from(document.querySelectorAll('[data-tile]')).find((t) => (t.textContent ?? '').includes(tr('UTILITY')))!;
  const n1 = host.state!.total;
  const t2c = center(t2);
  fire(t2, 'contextmenu', t2c.x, t2c.y); await settle();
  const quitar = Array.from(document.querySelectorAll('.rs-menu button')).find((b) => b.textContent === L('REMOVE', 'QUITAR')) as HTMLButtonElement;
  ok('menu contextual aparece', !!quitar);
  quitar?.click(); await settle();
  ok('menu contextual QUITAR', host.state!.total === n1 - 1);

  // 12. nodo SPLIT abre el Prism; toggle SPLIT apaga los caminos
  click(document.querySelector(`button[aria-label^="${L('Signal splitter', 'Divisor de señal')}"]`)!); await settle();
  ok('nodo SPLIT muestra Prism', barText().includes(tr('SPLITTER') + ' · PRISM PR-2'));
  const splitBtn = document.querySelector(`button[aria-label="${tr('Dividir la señal en dos caminos')}"]`)!;
  click(splitBtn); await settle();
  ok('toggle SPLIT', host.state!.split === false && host.state!.sel?.seg === 'pre' && host.state!.sel?.i === 0);

  // 13. BYPASS del seleccionado
  const byp = document.querySelector(`button[aria-label="${tr('Bypass del rack seleccionado')}"]`)!;
  const sp = host.state!.segs.pre[0].pool;
  click(byp); await settle();
  ok('BYPASS del seleccionado', params.bypass[sp] >= 0.5);

  // 14a. menus de presets: cadena (barra superior) y equipo (cabecera de la bahia)
  click($('[data-host="preset"]')!); await wait(30); await settle();
  const chainItems = Array.from(document.querySelectorAll('.rs-menu button')).map((b) => b.textContent ?? '');
  ok('menú de presets de cadena lista los presets', chainItems.some((t) => t.includes(L('MIX BUS', 'BUS DE MEZCLA'))), chainItems.length + ' elementos');
  window.dispatchEvent(new KeyboardEvent('keydown', { key: 'Escape' })); await settle();
  const rpChip = $('[data-host="rackpreset"]');
  if (rpChip) {
    click(rpChip); await wait(30); await settle();
    const rackItems = Array.from(document.querySelectorAll('.rs-menu button')).map((b) => b.textContent ?? '');
    ok('menú de presets del equipo lista los presets', rackItems.some((t) => t.includes(L('SAVE AS', 'GUARDAR COMO'))) && rackItems.length > 4, rackItems.length + ' elementos');
    window.dispatchEvent(new KeyboardEvent('keydown', { key: 'Escape' })); await settle();
  } else ok('botón PRESET del equipo visible', false);

  // 14b. jack IN: selector de entrada
  click($('[data-jack="in"]')!); await wait(30); await settle();
  const left = Array.from(document.querySelectorAll('.rs-menu button')).find((b) => (b.textContent ?? '').includes(L('LEFT ONLY', 'SOLO IZQUIERDA'))) as HTMLButtonElement | undefined;
  ok('jack IN abre el selector de entrada', !!left);
  left?.click(); await wait(30); await settle();
  ok('entrada en SOLO L', host.state!.io?.in === 'LEFT' && ($('[data-jack="in"]')!.textContent ?? '').includes(L('L ONLY', 'SOLO L')));
  window.dispatchEvent(new KeyboardEvent('keydown', { key: 'z', ctrlKey: true })); await wait(30); await settle();
  ok('Ctrl+Z devuelve la entrada a ESTÉREO', host.state!.io?.in === 'STEREO');

  // 14. deshacer / rehacer (Ctrl+Z / Ctrl+Shift+Z)
  window.dispatchEvent(new KeyboardEvent('keydown', { key: 'z', ctrlKey: true, bubbles: true })); await wait(30); await settle();
  ok('Ctrl+Z deshace el BYPASS', params.bypass[sp] < 0.5, `bypass=${params.bypass[sp]}`);
  window.dispatchEvent(new KeyboardEvent('keydown', { key: 'z', ctrlKey: true, shiftKey: true, bubbles: true })); await wait(30); await settle();
  ok('Ctrl+Shift+Z rehace', params.bypass[sp] >= 0.5);

  // 15. Pulsar: pantalla tactil (doble toque añade una banda; arrastre del punto mueve FREQ/GAIN)
  click(Array.from(document.querySelectorAll('[data-lib]')).find((b) => (b as HTMLElement).dataset.lib === 'pulsar')!); await settle(); await wait(30); await settle();
  const cv = document.querySelector('[data-host="bay"] .rs-scr-cv') as HTMLCanvasElement | null;
  ok('Pulsar monta su pantalla', !!cv);
  if (cv) {
    const panel = (host as any).panel as { pos(id: string): number; local: Record<string, any> };
    const r = cv.getBoundingClientRect();
    const x = r.left + r.width * 0.55, y = r.top + r.height * 0.3;
    const count = () => Array.from({ length: 8 }, (_, b) => panel.pos(`e${b + 1}_on`) >= 0.5).filter(Boolean).length;
    const n0 = count();
    fire(cv, 'dblclick', x, y); await settle();
    const b = panel.local.band ?? 0, id = (f: string) => `e${b + 1}_${f}`;
    ok('doble toque añade una banda (campana con ganancia)', count() === n0 + 1 && panel.pos(id('gain')) > 0.55, `bandas ${n0} -> ${count()}, banda ${b + 1}, gain=${panel.pos(id('gain')).toFixed(2)}`);
    const f0 = panel.pos(id('freq')), g0 = panel.pos(id('gain'));
    fire(cv, 'pointerdown', x, y);
    for (let i = 1; i <= 5; i++) fire(cv, 'pointermove', x + i * 10, y + i * 6);
    fire(cv, 'pointerup', x + 50, y + 30);
    ok('arrastre del punto mueve FREQ y GAIN', panel.pos(id('freq')) > f0 + 0.01 && panel.pos(id('gain')) < g0 - 0.01, `freq ${f0.toFixed(3)} -> ${panel.pos(id('freq')).toFixed(3)}, gain ${g0.toFixed(3)} -> ${panel.pos(id('gain')).toFixed(3)}`);
    await settle();
    const fk = Array.from(document.querySelectorAll('[data-host="bay"] [data-kind="knob"]')).find((k) => (k as any).__ctl?.ctl === id('freq'));
    ok('perilla FREQ ligada a la banda elegida', !!fk);
    const chip2 = Array.from(document.querySelectorAll('.rs-scr-bar .rs-chip')).find((b) => b.textContent === '2') as HTMLButtonElement;
    chip2?.click(); await settle();
    const fk2 = Array.from(document.querySelectorAll('[data-host="bay"] [data-kind="knob"]')).find((k) => (k as any).__ctl?.ctl === 'e2_freq');
    ok('botón de pantalla 2 cambia las perillas a la banda 2', !!fk2);
  }

}

/** Ventana de un plugin suelto (?unit=clave&selftest=1). */
export async function runUnitSelfTest() {
  const pre = document.createElement('pre');
  pre.id = 'selftest';
  const out: string[] = [];
  const ok = (name: string, cond: boolean, info = '') => out.push(`${cond ? 'PASS' : 'FAIL'} ${name}${info ? ' — ' + info : ''}`);
  const q = (id: string) => document.querySelector(`[data-unit="${id}"]`) as HTMLElement;
  const items = () => Array.from(document.querySelectorAll('.rs-menu button')) as HTMLElement[];
  // espera a que se cumpla (hasta 3 s): la pagina dibuja en requestAnimationFrame y puede ir lenta
  const until = async (f: () => boolean) => { for (let i = 0; i < 100; i++) { if (f()) return true; await wait(30); } return f(); };
  try {
    await until(() => !!document.querySelector('[data-unit="panel"] div'));
    const face = Array.from(document.querySelectorAll<HTMLElement>('[data-unit="panel"] div')).find((d) => d.style.width === '1600px')!.getBoundingClientRect();
    ok('el equipo entra entero en la ventana', face.left >= 0 && face.right <= innerWidth + 1 && face.bottom <= innerHeight + 1 && face.top >= q('undo').getBoundingClientRect().bottom, `${Math.round(face.top)}..${Math.round(face.bottom)} de ${innerHeight}`);

    const knob = document.querySelector('[data-kind="knob"]');
    if (knob) {
      const c = center(knob), v0 = params.version;
      fire(knob, 'pointerdown', c.x, c.y); fire(knob, 'pointermove', c.x, c.y - 20);
      if (params.version === v0) fire(knob, 'pointermove', c.x, c.y + 40);   // ya estaba en el tope: hacia abajo
      fire(knob, 'pointerup', c.x, c.y);
      ok('arrastre de perilla cambia el valor', params.version > v0);
      ok('se puede deshacer', await until(() => q('undo').style.opacity === '1'));
      await wait(700);
      click(q('undo'));
      ok('deshacer habilita rehacer', await until(() => q('redo').style.opacity === '1'));
    }
    click(q('preset')); await until(() => !!document.querySelector('.rs-menu'));
    const m = document.querySelector('.rs-menu')!, r = m.getBoundingClientRect();
    ok('menú de presets cabe en la ventana', r.top >= 0 && r.bottom <= innerHeight && r.right <= innerWidth && m.scrollHeight <= m.clientHeight + 1, `${items().length} elementos, ${Math.round(r.width)}x${Math.round(r.height)}`);
    const first = items()[0], name = first.textContent!.trim();
    first.click();
    ok('cargar un preset lo muestra en la barra', await until(() => q('preset').textContent!.includes(name)), name);
    click(q('bypass'));
    ok('bypass', await until(() => q('bypass').getAttribute('aria-pressed') === 'true'));
    click(q('menu')); await until(() => !!document.querySelector('.rs-menu'));
    const s = document.querySelector('.rs-menu')!.getBoundingClientRect();
    ok('menú de ajustes cabe en la ventana', s.right <= innerWidth && s.bottom <= innerHeight, `ventana ${innerWidth}x${innerHeight}`);
  } catch (e: any) { out.push('ERROR ' + (e?.stack ?? e)); }
  pre.textContent = [...out, 'END'].join('\n');
  document.body.appendChild(pre);
}
