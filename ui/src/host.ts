// Host "Heliostat" (DISENO.md §10): plantilla Host.dc.html del prototipo con la cadena real del procesador.
import { View } from './dc';
import tHost from './templates/Host.dc.html?raw';
import { backend, HostState, MeterMsg, SlotInfo } from './bridge';
import { RACKS, BY_KEY, ROUTING, toValue, indexAt, paramIndex } from './spec';
import { params } from './store';
import { RackPanel } from './panel';
import { Shell } from './shell';
import { ui } from './uiScale';
import { L, raw, tr, presetLabel } from './i18n';

type Seg = 'pre' | 'a' | 'b' | 'post';
const SEGS: Seg[] = ['pre', 'a', 'b', 'post'];
const TILE = 96, STEP = 136, MAIN = 186, LA = 94, LB = 278;
const RING_ON = '0 0 0 3px #141413, 0 0 0 5px #ECE8DF, inset 0 1px 0 rgba(255,255,255,0.08)';
const RING_OFF = 'inset 0 1px 0 rgba(255,255,255,0.08), 0 2px 3px rgba(0,0,0,0.6)';
const UP = { rot: 'matrix(1 0 0 1 0 0)', shadow: 'translate(0 0)', tip: 'translate(0 0)' };
const DN = { rot: 'matrix(1 0 0 -1 0 56)', shadow: 'translate(0 22)', tip: 'translate(0 22)' };
const sw = (on: boolean) => ({ pressed: on ? 'true' : 'false', ...(on ? UP : DN) });
const cap = (s: string) => s.charAt(0) + s.slice(1).toLowerCase();

function patchHost(h: string): string {
  return h
    // nombre comercial (el prototipo dice "Rack Suite", provisional)
    .replace('Rack Suite</h1>', 'Heliostat</h1>')
    // deshacer / rehacer junto al preset (historial del host)
    .replace('<div style="flex: 1; display: flex; justify-content: center">', '<div style="flex: 1; display: flex; justify-content: center; align-items: center; gap: 8px">'
      + '<button data-host="undo" class="rs-hbtn" aria-label="' + L('Undo', 'Deshacer') + ' (Ctrl+Z)" title="' + L('Undo', 'Deshacer') + ' (Ctrl+Z)" style="opacity: {{undoOp}}">↶</button>'
      + '<button data-host="redo" class="rs-hbtn" aria-label="' + L('Redo', 'Rehacer') + ' (Ctrl+Shift+Z)" title="' + L('Redo', 'Rehacer') + ' (Ctrl+Shift+Z)" style="opacity: {{redoOp}}; margin-right: 6px">↷</button>')
    // preset del equipo seleccionado, en la cabecera de la bahia
    .replace('<span style="font-size: 12px; font-weight: 600; letter-spacing: 0.16em; color: #B8B3A8">{{selWhere}}</span>\n<span style="flex: 1"></span>',
      '<span style="font-size: 12px; font-weight: 600; letter-spacing: 0.16em; color: #B8B3A8">{{selWhere}}</span>\n<span style="flex: 1"></span>'
      + '<sc-if value="{{rackPresetVis}}"><button data-host="rackpreset" class="rs-rpchip" aria-label="' + L('Rack presets', 'Presets del equipo') + '"><span class="rs-rpk">PRESET</span>{{rackPresetText}} ▾</button></sc-if>')
    .replace('box-shadow: inset -1px 0 0 #000; display: flex; flex-direction: column; gap: 6px; overflow: hidden', 'box-shadow: inset -1px 0 0 #000; display: flex; flex-direction: column; gap: 6px; overflow-x: hidden; overflow-y: auto')
    .replace('<div style="display: flex; align-items: center; gap: 10px; height: 34px;', '<div data-host="preset" role="button" tabindex="0" aria-label="' + L('Preset menu', 'Menú de presets') + '" style="cursor: pointer; display: flex; align-items: center; gap: 10px; height: 34px;')
    .replace('>CRUNCH LEAD · DOBLE CAMINO</span>', '>{{presetText}}</span>')
    .replace('<span>CPU 9%</span>', '<span>CPU {{cpu}}%</span>')
    .replace('<div style="display: flex; align-items: flex-end; gap: 10px">', '<div data-host="menu" role="button" tabindex="0" aria-label="' + L('Interface settings', 'Ajustes de la interfaz') + '" style="display: flex; align-items: flex-end; gap: 10px; cursor: pointer">')
    .replace(/<sc-if value="\{\{(bay[\w.]*|bayXo|bayMix)\}\}"[\s\S]*?<\/sc-if>\s*/g, '')
    .replace('<div style="position: absolute; left: 240px; top: 92px; width: 1360px; height: 402px;', '<div data-host="bay" style="position: absolute; left: 240px; top: 92px; width: 1360px; height: 402px;')
    .replace('<button aria-label="{{it.aria}}" onClick="{{it.add}}" style="', '<button aria-label="{{it.aria}}" data-lib="{{it.key}}" onClick="{{it.add}}" style="opacity: {{it.opacity}}; ')
    .replace('<button aria-label="{{t.aria}}" aria-pressed="{{t.pressed}}" onClick="{{t.pick}}"', '<button aria-label="{{t.aria}}" data-tile="{{t.id}}" aria-pressed="{{t.pressed}}" onClick="{{t.pick}}"')
    .replace('<div style="position: absolute; left: {{j.x}}px; top: {{j.y}}px; width: 48px; display: flex; flex-direction: column; align-items: center; gap: 6px">',
      '<div data-jack="{{j.key}}" role="button" tabindex="0" aria-label="{{j.aria}}" title="{{j.aria}}" style="position: absolute; left: {{j.x}}px; top: {{j.y}}px; width: 48px; display: flex; flex-direction: column; align-items: center; gap: 6px; cursor: pointer">')
    .replace('<span style="font-size: 12px; font-weight: 700; letter-spacing: 0.2em; color: #E2DED4">{{j.label}}</span>',
      '<span style="font-size: 12px; font-weight: 700; letter-spacing: 0.2em; color: #E2DED4">{{j.label}}</span><span style="margin-top: -5px; font-size: 10px; font-weight: 700; letter-spacing: 0.14em; color: {{j.ink}}; white-space: nowrap">{{j.sub}}</span>')
    .replace('<div style="position: relative; width: {{graphW}}px;', '<div data-host="canvas" style="position: relative; width: {{graphW}}px;')
    .replace('<div aria-hidden="true" style="position: absolute; left: {{slotX}}px;', '<div aria-hidden="true" data-host="slot" style="background: {{slotBg}}; position: absolute; left: {{slotX}}px;');
}

interface DropSlot { seg: Seg; index: number; x: number; y: number; h: number }

export class Host extends Shell {
  private view: View;
  private panel: RackPanel | null = null;
  private cpu = 0; private ga = 1; private gb = 1;
  private slots: DropSlot[] = [];
  private suppressClick = false;
  private ins: HTMLDivElement;
  private ghost: HTMLDivElement | null = null;

  constructor(private app: HTMLElement) {
    super();
    this.view = new View(patchHost(tHost));
    this.view.mount(app);
    this.ins = document.createElement('div');
    this.ins.className = 'rs-ins';
    params.onChange(() => (this.dirty = true));
    this.attach();
    const loop = () => { if (this.dirty) { this.dirty = false; this.render(); } requestAnimationFrame(loop); };
    requestAnimationFrame(loop);
  }

  /** Dibuja ya lo pendiente (lo usa la prueba automatica). */
  flush() { if (this.dirty) { this.dirty = false; this.render(); } }
  meters(m: MeterMsg) {
    this.cpu = m.cpu; this.ga = m.ga; this.gb = m.gb;
    if (this.panel) this.panel.meters.update(m.m && m.m.target === this.panelId ? m.m : undefined);
    this.dirty = true;
  }

  // ---------------------------------------------------------------------------
  private sel() { return this.state?.sel; }
  private slotAt(seg: string, i: number): SlotInfo | undefined { return (this.state?.segs as any)?.[seg]?.[i]; }

  private pathCount(seg: Seg) { return this.state ? this.state.segs[seg].length : 0; }

  private render() {
    const st = this.state;
    if (!st) return;
    const chain = st.segs;
    const split = st.split;
    const sel = st.sel;
    const isMix = sel?.seg === 'mix', isXo = sel?.seg === 'split', isNode = isMix || isXo;
    const selSlot = sel && !isNode ? this.slotAt(sel.seg, sel.i) : undefined;
    const selSpec = selSlot ? BY_KEY[selSlot.type] : undefined;

    // routing (para las etiquetas de los nodos y los cables)
    const xoSpec = ROUTING.prism, mxSpec = ROUTING.equinox;
    const xo = (id: string) => params.get('prism', paramIndex(xoSpec, id), xoSpec.params[paramIndex(xoSpec, id)].def);
    const mx = (id: string) => params.get('equinox', paramIndex(mxSpec, id), mxSpec.params[paramIndex(mxSpec, id)].def);
    const xoParam = (id: string) => xoSpec.params[paramIndex(xoSpec, id)];
    const mode = indexAt(xoParam('mode'), xo('mode'));
    const swapOn = xo('swap') >= 0.5;
    const prismOn = xo('power') >= 0.5;
    const modeKey = prismOn ? (['full', 'band', 'lr', 'ms'] as const)[mode] : 'full';

    const tiles: any[] = [];
    const W = { main: '', a: '', b: '' } as Record<string, string>;
    let bucket = 'main';
    const seg = (x1: number, y1: number, x2: number, y2: number) => {
      if (y1 === y2) W[bucket] += `M${x1} ${y1} L${x2} ${y2} `;
      else { const m = (x1 + x2) / 2; W[bucket] += `M${x1} ${y1} C${m} ${y1} ${m} ${y2} ${x2} ${y2} `; }
    };
    const slots: DropSlot[] = [];
    const addTile = (s: SlotInfo, segName: Seg, i: number, x: number, cy: number) => {
      const t = BY_KEY[s.type];
      const isSel = !!sel && sel.seg === segName && sel.i === i;
      const byp = params.bypass[s.pool] >= 0.5;
      tiles.push({
        id: s.id, x, y: cy - TILE / 2, color: t.color, ink: t.ink, gf: t.gf || 'M0 0', gs: t.gs || 'M0 0',
        label: t.type, sub: t.name + ' ' + t.code,
        aria: `${tr(t.type, t.key)}, ${t.name.toUpperCase()} ${t.code}${byp ? L(', bypassed', ', en bypass') : ''}`, pressed: isSel ? 'true' : 'false',
        opacity: byp ? 0.4 : 1,
        ring: isSel ? '0 0 0 3px #141413, 0 0 0 5px #ECE8DF, inset 0 1px 0 rgba(255,255,255,0.25), inset 0 -2px 0 rgba(0,0,0,0.25)' : 'inset 0 1px 0 rgba(255,255,255,0.25), inset 0 -2px 0 rgba(0,0,0,0.25), 0 2px 3px rgba(0,0,0,0.55)',
        pick: () => { if (!this.suppressClick) this.chain('select', segName, i); }
      });
    };
    let x = 24;
    const io = st.io ?? { in: 'STEREO', out: 'STEREO', busIn: 2, busOut: 2 };
    const IN_TXT: Record<string, string> = { STEREO: L('STEREO', 'ESTÉREO'), MONO: 'MONO L+R', LEFT: L('L ONLY', 'SOLO L'), RIGHT: L('R ONLY', 'SOLO R') };
    const OUT_TXT: Record<string, string> = { STEREO: L('STEREO', 'ESTÉREO'), MONO: 'MONO' };
    // con un bus mono de la DAW el selector no cambia nada: se indica "MONO" de la pista
    const inSub = io.busIn === 1 ? 'MONO · DAW' : IN_TXT[io.in] ?? io.in;
    const outSub = io.busOut === 1 ? 'MONO · DAW' : OUT_TXT[io.out] ?? io.out;
    const jackInk = (def: boolean) => (def ? '#8f8676' : '#D8913C');
    const jacks = [{ key: 'in', x, y: MAIN - 18, label: 'IN', sub: inSub, ink: jackInk(io.in === 'STEREO' || io.busIn === 1), aria: L(`Input: ${inSub}. Click to change`, `Entrada: ${inSub}. Clic para cambiar`) }];
    let prevR = x + 42, prevY = MAIN;
    x += 48 + 40;
    const line = (list: SlotInfo[], segName: Seg, cy: number) => {
      list.forEach((k, i) => {
        slots.push({ seg: segName, index: i, x: x - 20, y: cy, h: TILE });
        seg(prevR, prevY, x, cy); addTile(k, segName, i, x, cy); prevR = x + TILE; prevY = cy; x += STEP;
      });
      slots.push({ seg: segName, index: list.length, x: x - 20, y: cy, h: TILE });
    };
    line(chain.pre, 'pre', MAIN);
    const nodes: any[] = [], laneTags: any[] = [];
    if (split) {
      seg(prevR, prevY, x, MAIN);
      const hz = toValue(xoParam('freq'), xo('freq'));
      const fT = hz >= 1000 ? (hz / 1000).toFixed(hz >= 10000 ? 0 : 1) + 'k' : String(Math.round(hz));
      const xsub = { full: 'A + B', band: fT + ' Hz', lr: 'L / R', ms: 'M / S' }[modeKey] + (swapOn && modeKey !== 'full' ? ' ⇄' : '');
      const tg = { full: ['', ''], band: [L(' · LOWS', ' · GRAVES'), L(' · HIGHS', ' · AGUDOS')], lr: [L(' · LEFT', ' · IZQUIERDO'), L(' · RIGHT', ' · DERECHO')], ms: [' · MID', ' · SIDE'] }[modeKey];
      const tA = swapOn ? tg[1] : tg[0], tB = swapOn ? tg[0] : tg[1];
      nodes.push({
        key: 'split', x, y: MAIN - 38, label: 'SPLIT', sub: xsub,
        aria: L('Signal splitter: ', 'Divisor de señal: ') + { full: L('full copy to both paths', 'copia completa a ambos caminos'), band: L('by bands at ', 'por bandas en ') + fT + ' Hz', lr: L('left and right', 'izquierda y derecha'), ms: L('mid and side', 'mid y side') }[modeKey],
        pressed: isXo ? 'true' : 'false', pick: () => this.chain('select', 'split', 0), cursor: 'pointer', ring: isXo ? RING_ON : RING_OFF,
        icon: 'M3 10 H11 M11 10 C16 10 16 4 25 4 M11 10 C16 10 16 16 25 16'
      });
      const sR = x + 72; x += 72 + 40;
      const startX = x;
      const n = Math.max(chain.a.length, chain.b.length, 1);
      laneTags.push({ x: startX, y: LA - 70, label: raw(L('PATH A', 'CAMINO A') + tA) }, { x: startX, y: LB - 70, label: raw(L('PATH B', 'CAMINO B') + tB) });
      const mergeX = startX + n * STEP;
      ([['a', LA], ['b', LB]] as [Seg, number][]).forEach(([s, cy]) => {
        bucket = s; prevR = sR; prevY = MAIN; x = startX;
        line(chain[s], s, cy);
        seg(prevR, prevY, mergeX, MAIN);
      });
      bucket = 'main';
      x = mergeX;
      const bal = toValue(mxSpec.params[paramIndex(mxSpec, 'balance')], mx('balance'));
      const pA = Math.round((1 - bal) * 100), pB = 100 - pA;
      const phA = mx('phase_a') >= 0.5, phB = mx('phase_b') >= 0.5;
      const ph = (phA ? ' ØA' : '') + (phB ? ' ØB' : '');
      nodes.push({
        key: 'mix', x, y: MAIN - 38, label: 'MIX', sub: `${pA} · ${pB}${ph}`,
        aria: `${L('Path mix', 'Mezcla de caminos')}: A ${pA}%, B ${pB}%${phA ? L(', phase A inverted', ', fase A invertida') : ''}${phB ? L(', phase B inverted', ', fase B invertida') : ''}`,
        pressed: isMix ? 'true' : 'false', cursor: 'pointer', pick: () => this.chain('select', 'mix', 0), ring: isMix ? RING_ON : RING_OFF,
        icon: 'M3 4 C12 4 12 10 17 10 M3 16 C12 16 12 10 17 10 M17 10 H25'
      });
      prevR = x + 72; prevY = MAIN; x += 72 + 40;
    } else {
      line(chain.a, 'a', MAIN);
      // sin split, el camino A continua la linea: sus huecos son los mismos que los de SALIDA al inicio
    }
    line(chain.post, 'post', MAIN);
    const slotX = x, slotY = MAIN - 46;
    seg(prevR, prevY, x, MAIN);
    x += STEP;
    jacks.push({ key: 'out', x, y: MAIN - 18, label: 'OUT', sub: outSub, ink: jackInk(io.out === 'STEREO' || io.busOut === 1), aria: L(`Output: ${outSub}. Click to change`, `Salida: ${outSub}. Clic para cambiar`) });
    seg(slotX + 96, MAIN, x + 6, MAIN);
    const graphW = Math.max(1360, x + 56);
    this.slots = slots;

    // cables A/B: ganancia efectiva real (Equinox) por el envio del Prism (DISENO.md §10.6)
    const send = (id: string) => { const v = toValue(xoParam(id), xo(id)); return isFinite(v) ? Math.pow(10, v / 20) : 0; };
    const sendA = prismOn ? send(swapOn ? 'send_b' : 'send_a') : 1, sendB = prismOn ? send(swapOn ? 'send_a' : 'send_b') : 1;
    const wire = (d: string, gIn: number) => {
      const g = Math.max(0, gIn);
      return { d: d || 'M0 0', w: (1.5 + 3 * Math.min(1, g)).toFixed(1), op: (0.35 + 0.65 * Math.min(1, g)).toFixed(2), dash: g === 0 ? '4 6' : 'none' };
    };

    const atLimit = st.atLimit;
    // categorias de la biblioteca: el campo 'group' de racks.json (scripts/add-pitch-filter-racks.py)
    const groups: [string, string[]][] = ['DINÁMICA', 'EQ Y FILTROS', 'SATURACIÓN Y REALCE', 'AMPS Y DRIVE', 'MODULACIÓN', 'REVERB Y DELAY', 'AFINACIÓN Y VOZ', 'UTILIDADES']
      .map((g) => [g, [] as string[]]);
    for (const r of RACKS) (groups.find((g) => g[0] === r.group) ?? groups[groups.length - 1])[1].push(r.key);
    const order = ['solstice', 'zenith', 'nebula', 'comet', 'nova', 'eclipse', 'dusk', 'horizon', 'pulsar', 'quasar', 'ember', 'sirius', 'flare', 'vulcan',
      'aurora', 'orbit', 'gemini', 'corona', 'twilight', 'lyra', 'vega', 'umbra', 'meridian', 'nimbus', 'parallax', 'halo', 'lumen'];
    groups.forEach((g) => g[1].sort((a, b) => order.indexOf(a) - order.indexOf(b)));
    const library = groups.map(([title, keys]) => ({
      title,
      items: keys.map((k) => {
        const t = BY_KEY[k];
        return {
          key: k, color: t.color, ink: t.ink, gf: t.gf || 'M0 0', gs: t.gs || 'M0 0', name: cap(t.name), fn: `${t.type} · ${t.u}U`,
          aria: L('Insert ', 'Insertar ') + t.name.toUpperCase(), opacity: atLimit ? 0.4 : 1,
          add: () => { if (!this.suppressClick && !atLimit) this.chain('insert', k); }
        };
      })
    }));

    const where = isMix ? L('JOINS PATH A AND PATH B', 'UNE EL CAMINO A Y EL CAMINO B') : isXo ? L('SPLITS THE SIGNAL INTO PATH A AND PATH B', 'DIVIDE LA SEÑAL EN CAMINO A Y CAMINO B')
      : sel && selSlot ? ({ pre: L('INPUT', 'ENTRADA'), a: L('PATH A', 'CAMINO A'), b: L('PATH B', 'CAMINO B'), post: L('OUTPUT', 'SALIDA') } as any)[sel.seg] + L(' · POSITION ', ' · POSICIÓN ') + (sel.i + 1) : '';
    const bypassOn = !!selSlot && params.bypass[selSlot.pool] >= 0.5;

    this.view.update({
      tiles, jacks, nodes, laneTags, wiresD: W.main || 'M0 0', graphW,
      wA: wire(W.a, this.ga * sendA * 1.25), wB: wire(W.b, this.gb * sendB * 1.25),
      tileActions: !isNode && !!selSlot, slotX, slotY, library, slotBg: 'transparent',
      selName: isMix ? 'A/B MIXER · EQUINOX EX-2' : isXo ? 'SPLITTER · PRISM PR-2' : selSpec ? `${tr(selSpec.type, selSpec.key)} · ${selSpec.name.toUpperCase()} ${selSpec.code}` : L('NOTHING SELECTED', 'SIN SELECCIÓN'),
      selColor: isNode ? '#D9D3C4' : selSpec ? selSpec.color : '#3a3834',
      selWhere: where,
      countText: `${st.count} ${L('RACKS IN CHAIN', 'RACKS EN CADENA')}`,
      cpu: this.cpu,
      presetText: raw(presetLabel(st.preset.name) + (st.preset.dirty ? ' *' : '')),
      undoOp: st.canUndo ? 1 : 0.35, redoOp: st.canRedo ? 1 : 0.35,
      rackPresetVis: !isNode && !!selSlot,
      rackPresetText: selSlot ? (selSlot.preset ? raw(presetLabel(selSlot.preset, selSlot.type) + (selSlot.presetDirty ? ' *' : '')) : '—') : '',
      splitSw: sw(split),
      bypassSw: sw(!bypassOn),
      toggleSplit: () => this.chain('split', !split),
      toggleBypass: () => { if (selSlot) this.chain('bypass', selSlot.id); },
      removeSel: () => { if (selSlot) this.chain('remove', selSlot.id); }
    });

    this.updateBay(isXo ? 'prism' : isMix ? 'equinox' : selSlot ? selSlot.id : '', selSlot);
    this.panel?.render();
  }

  // ---------------------------------------------------------------------------
  private updateBay(id: string, slot: SlotInfo | undefined) {
    const bay = this.view.root.querySelector('[data-host="bay"]') as HTMLElement;
    const key = id === 'prism' ? 'prism' : id === 'equinox' ? 'equinox' : slot?.type ?? '';
    if (this.panelId !== id || (this.panel && this.panel.key !== key)) {
      bay.innerHTML = '';
      this.panel?.dispose();
      this.panel = null;
      this.panelId = id;
      if (key) {
        const target = key === 'prism' ? 'prism' : key === 'equinox' ? 'equinox' : slot!.pool;
        this.panel = new RackPanel(key, target, { flare: (op, kind, extra) => this.flare(op, kind, extra) });
        const u = this.panel.rv.u;
        const frame = document.createElement('div');
        frame.className = 'rs-bay-frame';
        frame.style.top = u === 1 ? '57px' : '0px';
        frame.style.width = '1760px';
        frame.style.height = u === 1 ? '372px' : '520px';
        bay.appendChild(frame);
        this.panel.view.mount(frame);
      }
    }
    if (this.panel && slot) this.panel.files = { amp: slot.amp, ir: slot.ir };
  }


  // ---------------------------------------------------------------------------
  // Arrastre desde la biblioteca y entre cuadros (eventos de puntero, INSTRUCCIONES.md §3.1)
  private canvasPoint(e: PointerEvent): { x: number; y: number; inside: boolean } {
    const canvas = this.view.root.querySelector('[data-host="canvas"]') as HTMLElement;
    const r = canvas.getBoundingClientRect();
    const x = (e.clientX - r.left) / ui.scale, y = (e.clientY - r.top) / ui.scale;
    const viewport = canvas.parentElement!.getBoundingClientRect();
    const inside = e.clientX >= viewport.left && e.clientX <= viewport.right && e.clientY >= viewport.top && e.clientY <= viewport.bottom;
    return { x, y, inside };
  }

  private nearestSlot(x: number, y: number, movingId?: string): DropSlot | null {
    const st = this.state!;
    let best: DropSlot | null = null, bd = Infinity;
    for (const s of this.slots) {
      if (s.seg === 'b' && !st.split) continue;
      const full = (s.seg === 'a' || s.seg === 'b') && this.pathCount(s.seg) >= st.maxPerPath;
      const fromSame = movingId && st.segs[s.seg].some((t) => t.id === movingId);
      if (full && !fromSame) continue;
      const d = Math.abs(x - s.x) + Math.abs(y - s.y) * 1.5;
      if (d < bd) { bd = d; best = s; }
    }
    return bd < 220 ? best : null;
  }

  private showIns(s: DropSlot | null) {
    const canvas = this.view.root.querySelector('[data-host="canvas"]') as HTMLElement;
    if (!s) { this.ins.style.display = 'none'; return; }
    if (this.ins.parentElement !== canvas) canvas.appendChild(this.ins);
    this.ins.style.display = 'block';
    this.ins.style.left = `${s.x - 1.5}px`;
    this.ins.style.top = `${s.y - s.h / 2}px`;
    this.ins.style.height = `${s.h}px`;
  }

  private startDrag(e: PointerEvent, kind: 'lib' | 'tile', key: string, color: string, glyph: { gf: string; gs: string; ink: string }) {
    const x0 = e.clientX, y0 = e.clientY;
    let active = false;
    const move = (ev: PointerEvent) => {
      if (!active && Math.abs(ev.clientX - x0) + Math.abs(ev.clientY - y0) < 6) return;
      if (!active) {
        active = true;
        this.ghost = document.createElement('div');
        this.ghost.className = 'rs-ghost';
        this.ghost.style.background = color;
        this.ghost.innerHTML = `<svg width="30" height="30" viewBox="0 0 40 40"><path d="${glyph.gf}" fill="${glyph.ink}"></path><path d="${glyph.gs}" fill="none" stroke="${glyph.ink}" stroke-width="2.6" stroke-linecap="round" stroke-linejoin="round"></path></svg>`;
        document.body.appendChild(this.ghost);
      }
      this.ghost!.style.left = `${ev.clientX - 24}px`;
      this.ghost!.style.top = `${ev.clientY - 24}px`;
      const p = this.canvasPoint(ev);
      this.showIns(p.inside ? this.nearestSlot(p.x, p.y, kind === 'tile' ? key : undefined) : null);
    };
    const up = (ev: PointerEvent) => {
      window.removeEventListener('pointermove', move);
      window.removeEventListener('pointerup', up);
      if (!active) return;
      this.suppressClick = true;
      setTimeout(() => (this.suppressClick = false), 0);
      this.ghost?.remove(); this.ghost = null;
      this.showIns(null);
      const p = this.canvasPoint(ev);
      if (!p.inside) return;
      const slotEl = this.view.root.querySelector('[data-host="slot"]') as HTMLElement;
      const sr = slotEl.getBoundingClientRect();
      const onPlus = ev.clientX >= sr.left && ev.clientX <= sr.right && ev.clientY >= sr.top && ev.clientY <= sr.bottom;
      const s = onPlus ? { seg: 'post' as Seg, index: this.pathCount('post') } : this.nearestSlot(p.x, p.y, kind === 'tile' ? key : undefined);
      if (!s) return;
      if (kind === 'lib') this.chain('insert', key, s.seg, s.index);
      else this.chain('move', key, s.seg, s.index);
    };
    window.addEventListener('pointermove', move);
    window.addEventListener('pointerup', up);
  }

  private attach() {
    const root = this.view.root;
    root.addEventListener('pointerdown', (e) => {
      if (e.button !== 0) return;
      const t = e.target as HTMLElement;
      const lib = t.closest('[data-lib]') as HTMLElement | null;
      if (lib && !this.state?.atLimit) {
        const r = BY_KEY[lib.dataset.lib!];
        this.startDrag(e, 'lib', r.key, r.color, r);
        return;
      }
      const tile = t.closest('[data-tile]') as HTMLElement | null;
      if (tile) {
        const s = SEGS.flatMap((g) => this.state!.segs[g]).find((x) => x.id === tile.dataset.tile);
        if (s) { const r = BY_KEY[s.type]; this.startDrag(e, 'tile', s.id, r.color, r); }
      }
    });

    root.addEventListener('contextmenu', (e) => {
      const tile = (e.target as HTMLElement).closest('[data-tile]') as HTMLElement | null;
      e.preventDefault();
      if (!tile) return;
      const id = tile.dataset.tile!;
      const loc = SEGS.map((g) => [g, this.state!.segs[g].findIndex((x) => x.id === id)] as const).find(([, i]) => i >= 0);
      if (loc) this.chain('select', loc[0], loc[1]);
      const s = SEGS.flatMap((g) => this.state!.segs[g]).find((x) => x.id === id)!;
      const byp = params.bypass[s.pool] >= 0.5;
      const items: [string, () => void, boolean?][] = [
        [byp ? L('REMOVE BYPASS', 'QUITAR BYPASS') : 'BYPASS', () => this.chain('bypass', id)],
        [L('REMOVE', 'QUITAR'), () => this.chain('remove', id)],
        [L('DUPLICATE', 'DUPLICAR'), () => this.chain('duplicate', id), this.state!.atLimit],
        [L('MOVE TO PATH A', 'MOVER AL CAMINO A'), () => this.chain('move', id, 'a', this.pathCount('a')), !this.state!.split || loc?.[0] === 'a' || this.pathCount('a') >= this.state!.maxPerPath],
        [L('MOVE TO PATH B', 'MOVER AL CAMINO B'), () => this.chain('move', id, 'b', this.pathCount('b')), !this.state!.split || loc?.[0] === 'b' || this.pathCount('b') >= this.state!.maxPerPath],
        [L('RESET TO DEFAULTS', 'REINICIAR AL VALOR POR DEFECTO'), () => this.chain('reset', id)]
      ];
      this.openMenu(e.clientX, e.clientY, items);
    });

    window.addEventListener('keydown', (e) => {
      if ((e.target as HTMLElement).tagName === 'INPUT') return;
      const sel = this.state?.sel;
      if ((e.key === 'Delete' || e.key === 'Backspace') && sel && sel.seg !== 'split' && sel.seg !== 'mix') {
        const s = this.slotAt(sel.seg, sel.i);
        if (s) { e.preventDefault(); this.chain('remove', s.id); }
      }
    });

    root.querySelector('[data-host="preset"]')!.addEventListener('click', (e) => this.presetMenu(e as MouseEvent));
    root.querySelector('[data-host="undo"]')!.addEventListener('click', () => this.history('undo'));
    root.querySelector('[data-host="redo"]')!.addEventListener('click', () => this.history('redo'));
    root.addEventListener('click', (e) => {
      const b = (e.target as HTMLElement).closest?.('[data-host="rackpreset"]') as HTMLElement | null;
      if (b) { const s = this.sel(); this.rackPresetMenu(b, s ? this.slotAt(s.seg, s.i) : undefined); }
      const j = (e.target as HTMLElement).closest?.('[data-jack]') as HTMLElement | null;
      if (j) this.ioMenu(j);
    });
    root.addEventListener('keydown', (e) => {
      const j = (e.target as HTMLElement).closest?.('[data-jack]') as HTMLElement | null;
      if (j && (e.key === 'Enter' || e.key === ' ')) { e.preventDefault(); this.ioMenu(j); }
    });
    root.querySelector('[data-host="menu"]')!.addEventListener('click', (e) => this.settingsMenu(e as MouseEvent));
  }

  // ---------------------------------------------------------------------------

  private async presetMenu(e: MouseEvent) {
    // la posicion se toma ANTES de esperar: tras el await, e.currentTarget ya es null
    const r = (e.currentTarget as HTMLElement).getBoundingClientRect();
    const list = (await backend.call('rsPreset', 'list')) as { name: string; factory: boolean }[];
    const cur = this.state?.preset.name;
    const pr = (op: string, ...a: any[]) => backend.call('rsPreset', op, ...a).then((s) => s && this.setState(s));
    const label = (p: { name: string; factory: boolean }) => (p.factory ? presetLabel(p.name) : p.name);
    const factoryNames = list.filter((p) => p.factory).flatMap((p) => [p.name.toUpperCase(), label(p)]);
    const curIsFactory = factoryNames.includes((cur ?? '').toUpperCase());
    // los de fabrica no se sobrescriben: GUARDAR sobre uno de fabrica pide un nombre nuevo
    const saveAs = () => this.askName(L('SAVE CHAIN AS', 'GUARDAR CADENA COMO'), curIsFactory ? '' : cur ?? '', (n) => {
      pr('saveAs', n).then(() => this.toast(L('CHAIN SAVED: ', 'CADENA GUARDADA: ') + n.toUpperCase()));
    }, (n) => factoryNames.includes(n.toUpperCase()) ? L('THAT NAME BELONGS TO A FACTORY PRESET', 'ESE NOMBRE ES DE UN PRESET DE FÁBRICA') : '');
    const entry = (p: { name: string; factory: boolean }) => [(p.name === cur ? '● ' : '   ') + label(p), () => pr('load', p.name)] as [string, () => void];
    const users = list.filter((p) => !p.factory);
    const items: [string, () => void, boolean?][] = [
      [L('◀  PREVIOUS', '◀  ANTERIOR'), () => pr('prev')], [L('NEXT  ▶', 'SIGUIENTE  ▶'), () => pr('next')], ['-', () => {}],
      [L('FACTORY', 'DE FÁBRICA'), () => {}, true],
      ...list.filter((p) => p.factory).map(entry),
      ['-', () => {}],
      [L('MY CHAINS', 'MIS CADENAS'), () => {}, true],
      ...(users.length ? users.map(entry) : [[L('   (none saved yet)', '   (todavía no guardaste ninguna)'), () => {}, true] as [string, () => void, boolean]]),
      ['-', () => {}],
      [L('SAVE', 'GUARDAR'), () => (curIsFactory ? saveAs() : pr('save').then(() => this.toast(L('CHAIN SAVED: ', 'CADENA GUARDADA: ') + cur)))],
      [L('SAVE AS…', 'GUARDAR COMO…'), saveAs],
      [L('RENAME…', 'RENOMBRAR…'), () => this.askName(L('NEW NAME', 'NUEVO NOMBRE'), cur ?? '', (n) => pr('rename', n), (n) => factoryNames.includes(n.toUpperCase()) ? L('THAT NAME BELONGS TO A FACTORY PRESET', 'ESE NOMBRE ES DE UN PRESET DE FÁBRICA') : ''), curIsFactory],
      [L('DELETE', 'BORRAR'), () => pr('delete', cur).then(() => this.toast(L('CHAIN DELETED: ', 'CADENA BORRADA: ') + cur)), !users.some((p) => p.name === cur)],
      [L('EMPTY CHAIN', 'CADENA VACÍA'), () => pr('init')]
    ];
    this.openMenu(r.left, r.bottom + 4, items);
  }

  /** Selector de entrada o salida (clic en los jacks IN / OUT del patchbay). */
  private ioMenu(jack: HTMLElement) {
    const io = this.state?.io;
    if (!io) return;
    const isIn = jack.dataset.jack === 'in';
    const r = jack.getBoundingClientRect();
    const cur = isIn ? io.in : io.out;
    const monoBus = isIn ? io.busIn === 1 : io.busOut === 1;
    const opts: [string, string][] = isIn
      ? [['STEREO', L('STEREO', 'ESTÉREO')], ['MONO', 'MONO (L+R)'], ['LEFT', L('LEFT ONLY (INPUT 1)', 'SOLO IZQUIERDA (ENTRADA 1)')], ['RIGHT', L('RIGHT ONLY (INPUT 2)', 'SOLO DERECHA (ENTRADA 2)')]]
      : [['STEREO', L('STEREO', 'ESTÉREO')], ['MONO', 'MONO (L+R)']];
    const items: [string, () => void, boolean?][] = opts.map(([k, t]) => [(k === cur ? '● ' : '   ') + t, () => this.chain('io', isIn ? 'in' : 'out', k), monoBus] as [string, () => void, boolean]);
    if (monoBus) items.push(['-', () => {}], [L('THE DAW TRACK IS MONO', 'LA PISTA DE LA DAW ES MONO'), () => {}, true]);
    this.openMenu(r.left, r.bottom + 4, items);
  }






}
