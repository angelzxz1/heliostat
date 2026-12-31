// Pantallas tactiles de Nebula NB-6 (dinamica multibanda) y Pulsar PS-8 (EQ dinamico).
// Canvas para el grafico + una fila de "botones de pantalla" en DOM. Todo lo que se toca aqui
// mueve los mismos parametros que las perillas (automatizables, con gestos para el host).
import type { MeterView } from '../meters';
import { RackSpec, ParamSpec, toValue, toPosition, format, indexAt, positionForIndex } from '../spec';
import { L, tr } from '../i18n';
import { bandMag, bellMag, hasGain, T, TYPES, xOfF, fOfX, toDb, freqText, CURVE_F, SPEC_F } from './eqmath';

export interface ScreenApi {
  spec: RackSpec;
  local: Record<string, any>;
  pos(id: string): number;
  setPos(id: string, p: number): void;
  gesture(id: string, begin: boolean): void;
  meters(): MeterView;
  changed(): void;   // la UI local cambio (banda elegida): volver a pintar el panel
}

export interface Screen { draw(): void; dispose(): void }

const BAND_COLORS = ['#D8913C', '#C9B458', '#7FB069', '#4FA3A5', '#4E8FB8', '#8C7BC4', '#C0577F', '#C9693A'];
const INK = '#E8E4DA', DIM = 'rgba(232,228,218,0.45)', GRID = 'rgba(232,228,218,0.07)', GRID2 = 'rgba(232,228,218,0.14)';
const FONT = "600 11px 'Barlow Condensed', sans-serif";

// ---------------------------------------------------------------------------------------------
abstract class Base implements Screen {
  protected glass: HTMLElement;
  protected bar: HTMLElement;
  protected cv: HTMLCanvasElement;
  protected g: CanvasRenderingContext2D;
  protected info: HTMLElement;
  protected W = 800; protected H = 300;
  private pop: HTMLElement | null = null;
  private lastBar = '';

  constructor(host: HTMLElement, protected api: ScreenApi, protected accent: string) {
    this.glass = host.querySelector('[data-screen-glass]') as HTMLElement ?? host;
    this.glass.classList.add('rs-screen');
    this.bar = el('div', 'rs-scr-bar');
    this.cv = document.createElement('canvas');
    this.cv.className = 'rs-scr-cv';
    this.info = el('div', 'rs-scr-info');
    this.glass.append(this.bar, this.cv, this.info);
    this.g = this.cv.getContext('2d')!;
    this.cv.addEventListener('pointerdown', (e) => this.onDown(e));
    this.cv.addEventListener('pointermove', (e) => this.onMove(e));
    this.cv.addEventListener('pointerup', (e) => this.onUp(e));
    this.cv.addEventListener('pointercancel', (e) => this.onUp(e));
    this.cv.addEventListener('dblclick', (e) => { e.stopPropagation(); this.onDbl(this.pt(e)); });
    this.cv.addEventListener('wheel', (e) => { e.preventDefault(); e.stopPropagation(); this.onWheel(this.pt(e), e.deltaY < 0 ? 1 : -1, e.shiftKey); }, { passive: false });
    this.glass.addEventListener('pointerdown', (e) => { if (this.pop && !this.pop.contains(e.target as Node)) this.closePop(); });
  }

  dispose() { this.closePop(); }

  // --- utilidades de parametros ----------------------------------------------------------------
  protected P(id: string): ParamSpec { return this.api.spec.params.find((p) => p.id === id)!; }
  protected v(id: string): number { return toValue(this.P(id), this.api.pos(id)); }
  protected idx(id: string): number { return indexAt(this.P(id), this.api.pos(id)); }
  protected on(id: string): boolean { return this.api.pos(id) >= 0.5; }
  protected fmt(id: string): string { const p = this.P(id), t = format(p, this.api.pos(id)); return p.kind === 'sel' ? tr(t, this.api.spec.key) : t; }
  protected setV(id: string, v: number) { this.api.setPos(id, toPosition(this.P(id), v)); }
  protected tap(id: string, pos: number) { this.api.gesture(id, true); this.api.setPos(id, pos); this.api.gesture(id, false); }
  protected tapV(id: string, v: number) { this.tap(id, toPosition(this.P(id), v)); }
  protected flip(id: string) { this.tap(id, this.on(id) ? 0 : 1); }
  protected range(id: string): [number, number] { const s = this.P(id).scale as number[]; return [s[0], s[4]]; }
  protected clampV(id: string, v: number) { const [a, b] = this.range(id); return Math.max(Math.min(a, b), Math.min(Math.max(a, b), v)); }

  protected pt(e: MouseEvent) {
    const r = this.cv.getBoundingClientRect();
    return { x: ((e.clientX - r.left) / r.width) * this.W, y: ((e.clientY - r.top) / r.height) * this.H };
  }

  // --- arrastres con gesto ----------------------------------------------------------------------
  private drag: { ids: string[]; move: (x: number, y: number, fine: boolean) => void; id: number } | null = null;
  protected startDrag(e: PointerEvent, ids: string[], move: (x: number, y: number, fine: boolean) => void) {
    this.cv.setPointerCapture(e.pointerId);
    ids.forEach((id) => this.api.gesture(id, true));
    this.drag = { ids, move, id: e.pointerId };
  }
  private onDown(e: PointerEvent) {
    if (e.button !== 0) return;
    e.preventDefault(); e.stopPropagation();
    this.closePop();
    this.down(e, this.pt(e));
  }
  private onMove(e: PointerEvent) {
    const p = this.pt(e);
    if (this.drag) { this.drag.move(p.x, p.y, e.shiftKey || e.ctrlKey || e.metaKey); return; }
    this.cv.style.cursor = this.hover(p) ? 'grab' : 'crosshair';
  }
  private onUp(e: PointerEvent) {
    if (!this.drag) return;
    this.drag.ids.forEach((id) => this.api.gesture(id, false));
    this.drag = null;
    this.cv.releasePointerCapture?.(e.pointerId);
  }

  protected abstract down(e: PointerEvent, p: { x: number; y: number }): void;
  protected abstract hover(p: { x: number; y: number }): boolean;
  protected abstract onDbl(p: { x: number; y: number }): void;
  protected abstract onWheel(p: { x: number; y: number }, dir: number, fine: boolean): void;
  protected abstract paint(g: CanvasRenderingContext2D, m: MeterView): void;
  protected abstract chips(): Chip[];
  protected abstract readout(): string;

  // --- pintado -------------------------------------------------------------------------------
  draw() {
    const r = this.cv.getBoundingClientRect();
    if (r.width < 2) return;
    // tamano logico = tamano CSS del panel sin escalar; el lienzo se dibuja a 2x para que se vea nitido
    const w = Math.round(this.cv.clientWidth), h = Math.round(this.cv.clientHeight);
    const k = Math.max(2, Math.ceil(window.devicePixelRatio || 1));
    if (this.cv.width !== w * k || this.cv.height !== h * k) { this.cv.width = w * k; this.cv.height = h * k; }
    this.W = w; this.H = h;
    const g = this.g;
    g.setTransform(k, 0, 0, k, 0, 0);
    g.clearRect(0, 0, w, h);
    this.paint(g, this.api.meters());
    this.renderBar();
    const t = this.readout();
    if (this.info.textContent !== t) this.info.textContent = t;
  }

  protected gridF(g: CanvasRenderingContext2D, labels = true) {
    g.lineWidth = 1;
    for (const f of [20, 30, 40, 50, 60, 70, 80, 90, 100, 200, 300, 400, 500, 600, 700, 800, 900, 1000, 2000, 3000, 4000, 5000, 6000, 7000, 8000, 9000, 10000, 20000]) {
      const x = Math.round(xOfF(f, this.W)) + 0.5;
      const major = [100, 1000, 10000].includes(f);
      g.strokeStyle = major ? GRID2 : GRID;
      g.beginPath(); g.moveTo(x, 0); g.lineTo(x, this.H); g.stroke();
    }
    if (!labels) return;
    g.font = FONT; g.fillStyle = DIM; g.textAlign = 'center'; g.textBaseline = 'bottom';
    for (const [f, t] of [[50, '50'], [100, '100'], [200, '200'], [500, '500'], [1000, '1k'], [2000, '2k'], [5000, '5k'], [10000, '10k']] as [number, string][])
      g.fillText(t, xOfF(f, this.W), this.H - 3);
  }

  /** Espectro (dBFS) con piso floor; pre = linea, post = relleno. */
  protected spectrum(g: CanvasRenderingContext2D, m: MeterView, yOf: (db: number) => number, tilt = 3) {
    const path = (arr: number[]) => {
      g.beginPath();
      arr.forEach((db, i) => {
        const f = SPEC_F[i];
        // inclinacion de +3 dB/oct (pivote en 1 kHz): la musica se ve plana, como en los analizadores de estudio
        const d = db + tilt * Math.log2(f / 1000);
        const x = xOfF(f, this.W), y = yOf(d);
        if (i === 0) g.moveTo(x, y); else g.lineTo(x, y);
      });
    };
    if (m.specPre?.length) {
      path(m.specPre);
      g.strokeStyle = 'rgba(232,228,218,0.22)'; g.lineWidth = 1; g.stroke();
    }
    if (m.spec?.length) {
      path(m.spec);
      g.lineTo(this.W, this.H); g.lineTo(0, this.H); g.closePath();
      const grad = g.createLinearGradient(0, 0, 0, this.H);
      grad.addColorStop(0, 'rgba(150,170,180,0.30)'); grad.addColorStop(1, 'rgba(150,170,180,0.04)');
      g.fillStyle = grad; g.fill();
    }
  }

  protected node(g: CanvasRenderingContext2D, x: number, y: number, color: string, label: string, sel: boolean) {
    g.beginPath(); g.arc(x, y, sel ? 11 : 9, 0, Math.PI * 2);
    g.fillStyle = sel ? color : 'rgba(10,13,14,0.85)'; g.fill();
    g.lineWidth = 2; g.strokeStyle = color; g.stroke();
    g.font = "700 12px 'Barlow Condensed', sans-serif"; g.textAlign = 'center'; g.textBaseline = 'middle';
    g.fillStyle = sel ? '#0a0d0e' : color; g.fillText(label, x, y + 0.5);
  }

  // --- botones de pantalla -------------------------------------------------------------------
  private renderBar() {
    const chips = this.chips();
    const sig = JSON.stringify(chips.map((c) => [c.label, c.on, c.color, c.dim, c.sep, c.right]));
    if (sig === this.lastBar) return;
    this.lastBar = sig;
    this.bar.innerHTML = '';
    for (const c of chips) {
      if (c.sep) { const s = el('span', 'rs-scr-sep'); this.bar.appendChild(s); continue; }
      const b = el('button', 'rs-chip') as HTMLButtonElement;
      if (c.right) b.classList.add('rs-chip-right');
      b.textContent = c.label;
      if (c.on) b.classList.add('on');
      if (c.dim) b.classList.add('dim');
      if (c.color) b.style.setProperty('--chip', c.color);
      if (c.aria) b.setAttribute('aria-label', c.aria);
      b.setAttribute('aria-pressed', c.on ? 'true' : 'false');
      b.addEventListener('pointerdown', (e) => e.stopPropagation());
      b.addEventListener('click', (e) => {
        e.stopPropagation();
        if (c.options) this.openPop(b, c.options);
        else c.act?.();
      });
      this.bar.appendChild(b);
    }
  }
  private closePop() { this.pop?.remove(); this.pop = null; }
  private openPop(anchor: HTMLElement, opts: { label: string; on: boolean; act: () => void }[]) {
    this.closePop();
    const p = el('div', 'rs-scr-pop');
    for (const o of opts) {
      const b = el('button', 'rs-chip') as HTMLButtonElement;
      b.textContent = o.label;
      if (o.on) b.classList.add('on');
      b.addEventListener('pointerdown', (e) => e.stopPropagation());
      b.addEventListener('click', (e) => { e.stopPropagation(); this.closePop(); o.act(); });
      p.appendChild(b);
    }
    this.glass.appendChild(p);
    const gr = this.glass.getBoundingClientRect(), ar = anchor.getBoundingClientRect();
    const s = gr.width / this.glass.offsetWidth;   // escala del bastidor
    p.style.left = `${Math.min((ar.left - gr.left) / s, this.glass.offsetWidth - p.offsetWidth - 6)}px`;
    p.style.top = `${(ar.bottom - gr.top) / s + 4}px`;
    this.pop = p;
  }
  /** Lista de opciones de un selector, para el menu de pantalla. */
  protected optionsOf(id: string, names?: string[]) {
    const p = this.P(id), cur = this.idx(id);
    return p.options.map((o, i) => ({ label: names?.[i] ?? tr(o, this.api.spec.key), on: i === cur, act: () => this.tap(id, positionForIndex(p, i)) }));
  }
}

interface Chip {
  label: string; on?: boolean; dim?: boolean; color?: string; sep?: boolean; right?: boolean; aria?: string;
  act?: () => void; options?: { label: string; on: boolean; act: () => void }[];
}
function el(tag: string, cls: string) { const e = document.createElement(tag); e.className = cls; return e; }

// =============================================================================================
// PULSAR PS-8 · EQ dinamico de 8 bandas
// =============================================================================================
const SLOPES = ['6 dB', '12 dB', '24 dB', '48 dB', '96 dB'];
const isCut = (t: number) => t === T.lowCut || t === T.highCut;

export class PulsarScreen extends Base {
  constructor(host: HTMLElement, api: ScreenApi) { super(host, api, '#4E8FB8'); }

  private get sel(): number { return this.api.local.band ?? 0; }
  private select(b: number) { if (b !== this.sel) { this.api.local.band = b; this.api.changed(); } }
  private id(b: number, f: string) { return `e${b + 1}_${f}`; }
  private cfg(b: number) {
    return { type: this.idx(this.id(b, 'type')), freq: this.v(this.id(b, 'freq')), gain: this.v(this.id(b, 'gain')), q: this.v(this.id(b, 'q')), slope: this.idx(this.id(b, 'slope')) };
  }
  private get span(): number { return this.api.local.span ?? 18; }
  private yOf(db: number) { const top = 8, bot = this.H - 18; return top + ((this.span - db) / (2 * this.span)) * (bot - top); }
  private dbOf(y: number) { const top = 8, bot = this.H - 18; return this.span - ((y - top) / (bot - top)) * 2 * this.span; }

  private nodeXY(b: number) {
    const c = this.cfg(b);
    return { x: xOfF(c.freq, this.W), y: this.yOf(hasGain(c.type) ? Math.max(-this.span, Math.min(this.span, c.gain)) : 0) };
  }
  private nodeAt(p: { x: number; y: number }): number {
    let best = -1, bd = 16;
    for (let b = 0; b < 8; b++) {
      if (!this.on(this.id(b, 'on'))) continue;
      const n = this.nodeXY(b), d = Math.hypot(n.x - p.x, n.y - p.y);
      if (d < bd) { bd = d; best = b; }
    }
    return best;
  }
  protected hover(p: { x: number; y: number }) { return this.nodeAt(p) >= 0; }

  protected down(e: PointerEvent, p: { x: number; y: number }) {
    const b = this.nodeAt(p);
    if (b < 0) return;
    this.select(b);
    const c = this.cfg(b), n = this.nodeXY(b);
    const fId = this.id(b, 'freq'), gId = this.id(b, 'gain');
    let lastX = p.x, lastY = p.y, fx = n.x, gy = n.y;
    this.startDrag(e, hasGain(c.type) ? [fId, gId] : [fId], (x, y, fine) => {
      const k = fine ? 0.15 : 1;
      fx += (x - lastX) * k; gy += (y - lastY) * k; lastX = x; lastY = y;
      this.setV(fId, this.clampV(fId, fOfX(fx, this.W)));
      if (hasGain(c.type)) this.setV(gId, this.clampV(gId, Math.round(this.dbOf(gy) * 10) / 10));
    });
  }

  protected onDbl(p: { x: number; y: number }) {
    const hit = this.nodeAt(p);
    if (hit >= 0) { this.tap(this.id(hit, 'on'), 0); return; }   // doble toque sobre un punto: lo apaga
    let b = -1;
    for (let i = 0; i < 8; i++) if (!this.on(this.id(i, 'on'))) { b = i; break; }
    if (b < 0) return;
    const f = fOfX(p.x, this.W);
    const type = f < 35 ? T.lowCut : f > 15000 ? T.highCut : T.bell;
    const ids = ['on', 'type', 'freq', 'gain', 'q'].map((x) => this.id(b, x));
    ids.forEach((id) => this.api.gesture(id, true));
    this.api.setPos(ids[1], positionForIndex(this.P(ids[1]), type));
    this.setV(ids[2], this.clampV(ids[2], f));
    this.setV(ids[3], type === T.bell ? Math.round(this.dbOf(p.y) * 10) / 10 : 0);
    this.setV(ids[4], 1);
    this.api.setPos(ids[0], 1);
    ids.forEach((id) => this.api.gesture(id, false));
    this.select(b);
  }

  protected onWheel(p: { x: number; y: number }, dir: number, fine: boolean) {
    const hit = this.nodeAt(p);
    const b = hit >= 0 ? hit : this.sel;
    if (hit >= 0) this.select(b);
    if (!this.on(this.id(b, 'on'))) return;
    const id = this.id(b, 'q');
    this.tap(id, Math.max(0, Math.min(1, this.api.pos(id) + dir * (fine ? 0.004 : 0.025))));
  }

  protected paint(g: CanvasRenderingContext2D, m: MeterView) {
    const fs = m.fs || 48000;
    this.gridF(g);
    // lineas de dB
    g.font = FONT; g.textAlign = 'left'; g.textBaseline = 'middle';
    const step = this.span <= 6 ? 2 : this.span <= 12 ? 3 : this.span <= 18 ? 6 : 10;
    for (let d = -this.span; d <= this.span; d += step) {
      const y = Math.round(this.yOf(d)) + 0.5;
      g.strokeStyle = d === 0 ? GRID2 : GRID; g.beginPath(); g.moveTo(0, y); g.lineTo(this.W, y); g.stroke();
      if (Math.abs(d) < this.span) { g.fillStyle = DIM; g.fillText((d > 0 ? '+' : '') + d, 4, y - 7); }
    }
    // analizador: -84..0 dBFS en toda la altura
    const top = 8, bot = this.H - 18;
    this.spectrum(g, m, (db) => top + (Math.max(-84, Math.min(0, db)) / -84) * (bot - top));

    const on = Array.from({ length: 8 }, (_, b) => this.on(this.id(b, 'on')));
    const cfgs = on.map((_, b) => this.cfg(b));
    const delta = (b: number) => (m.active ? m.extra[b] ?? 0 : 0);
    const dyn = (b: number) => Math.abs(this.v(this.id(b, 'range'))) > 0.05;

    // banda elegida: area bajo su curva
    const s = this.sel;
    if (on[s]) {
      g.beginPath();
      CURVE_F.forEach((f, i) => { const x = xOfF(f, this.W), y = this.yOf(toDb(bandMag(cfgs[s], fs, f))); if (i) g.lineTo(x, y); else g.moveTo(x, y); });
      g.lineTo(this.W, this.yOf(0)); g.lineTo(0, this.yOf(0)); g.closePath();
      g.fillStyle = hexA(BAND_COLORS[s], 0.16); g.fill();
    }
    // curva total estatica y la dinamica (con la accion de cada banda ahora mismo)
    const total = (withDyn: boolean) => CURVE_F.map((f) => {
      let db = 0;
      for (let b = 0; b < 8; b++) if (on[b]) {
        const c = withDyn && dyn(b) && hasGain(cfgs[b].type) ? { ...cfgs[b], gain: cfgs[b].gain + delta(b) } : cfgs[b];
        db += toDb(bandMag(c, fs, f));
      }
      return db;
    });
    const line = (pts: number[], color: string, w: number, dash: number[] = []) => {
      g.beginPath();
      pts.forEach((db, i) => { const x = xOfF(CURVE_F[i], this.W), y = this.yOf(Math.max(-this.span * 1.5, Math.min(this.span * 1.5, db))); if (i) g.lineTo(x, y); else g.moveTo(x, y); });
      g.setLineDash(dash); g.strokeStyle = color; g.lineWidth = w; g.stroke(); g.setLineDash([]);
    };
    const anyDyn = on.some((o, b) => o && dyn(b) && Math.abs(delta(b)) > 0.05);
    line(total(false), anyDyn ? 'rgba(232,228,218,0.45)' : INK, anyDyn ? 1.2 : 2, anyDyn ? [4, 4] : []);
    if (anyDyn) line(total(true), '#F1C36B', 2);

    // puntos
    for (let b = 0; b < 8; b++) {
      if (!on[b]) continue;
      const n = this.nodeXY(b);
      if (dyn(b) && hasGain(cfgs[b].type)) {
        // RANGE: corchete vertical desde la ganancia hasta ganancia + range; la accion actual como marca
        const r = this.v(this.id(b, 'range')), y2 = this.yOf(cfgs[b].gain + r);
        g.strokeStyle = hexA(BAND_COLORS[b], 0.7); g.lineWidth = 2;
        g.beginPath(); g.moveTo(n.x, n.y); g.lineTo(n.x, y2); g.moveTo(n.x - 5, y2); g.lineTo(n.x + 5, y2); g.stroke();
        const yd = this.yOf(cfgs[b].gain + delta(b));
        g.fillStyle = '#F1C36B'; g.fillRect(n.x - 7, yd - 1.5, 14, 3);
      }
      this.node(g, n.x, n.y, BAND_COLORS[b], String(b + 1), b === s);
    }
    if (!on.some(Boolean)) {
      g.font = "600 15px 'Barlow Condensed', sans-serif"; g.fillStyle = DIM; g.textAlign = 'center'; g.textBaseline = 'middle';
      g.fillText(L('DOUBLE-TAP TO ADD A BAND', 'DOBLE TOQUE PARA AÑADIR UNA BANDA'), this.W / 2, this.H / 2 - 30);
    }
  }

  protected chips(): Chip[] {
    const s = this.sel, t = this.idx(this.id(s, 'type'));
    const bandOn = this.on(this.id(s, 'on'));
    const chips: Chip[] = [];
    for (let b = 0; b < 8; b++)
      chips.push({ label: String(b + 1), on: b === s, dim: !this.on(this.id(b, 'on')), color: BAND_COLORS[b], aria: L('Band ', 'Banda ') + (b + 1), act: () => this.select(b) });
    chips.push({ sep: true, label: '' });
    chips.push({ label: bandOn ? 'ON' : 'OFF', on: bandOn, act: () => this.flip(this.id(s, 'on')), aria: L('Band on', 'Banda encendida') });
    chips.push({ label: tr(TYPES[t]) + ' ▾', options: this.optionsOf(this.id(s, 'type')) });
    if (isCut(t)) chips.push({ label: SLOPES[this.idx(this.id(s, 'slope'))] + '/OCT ▾', options: this.optionsOf(this.id(s, 'slope'), SLOPES.map((x) => x + '/OCT')) });
    chips.push({ label: this.fmt(this.id(s, 'place')) + ' ▾', options: this.optionsOf(this.id(s, 'place')) });
    const an = this.idx('analyzer');
    chips.push({ right: true, label: L('ANALYZER ', 'ANALIZADOR ') + this.P('analyzer').options[an] + ' ▾', on: an > 0, options: this.optionsOf('analyzer') });
    chips.push({ label: `±${this.span} dB ▾`, options: [6, 12, 18, 30].map((d) => ({ label: `±${d} dB`, on: d === this.span, act: () => { this.api.local.span = d; this.api.changed(); } })) });
    return chips;
  }

  protected readout(): string {
    const s = this.sel;
    if (!this.on(this.id(s, 'on'))) return L(`BAND ${s + 1} · OFF — double-tap the screen to add a band`, `BANDA ${s + 1} · APAGADA — doble toque en la pantalla para añadir una banda`);
    const t = this.idx(this.id(s, 'type'));
    const parts = [`${L('BAND', 'BANDA')} ${s + 1}`, tr(TYPES[t]), this.fmt(this.id(s, 'freq'))];
    if (hasGain(t)) parts.push(this.fmt(this.id(s, 'gain')));
    parts.push('Q ' + this.v(this.id(s, 'q')).toFixed(2));
    const r = this.v(this.id(s, 'range'));
    if (Math.abs(r) > 0.05 && hasGain(t)) parts.push(`${L('DYNAMICS', 'DINÁMICA')} ${r > 0 ? '+' : ''}${r.toFixed(1)} dB ${L('FROM', 'DESDE')} ${this.fmt(this.id(s, 'thresh'))}`);
    return parts.join('  ·  ');
  }
}

// =============================================================================================
// NEBULA NB-6 · dinamica de 4 bandas + 2 bandas dinamicas flotantes
// =============================================================================================
const NB_NAMES = ['LOW', 'LO-MID', 'HI-MID', 'HIGH', 'DYN 1', 'DYN 2'].map((s) => tr(s));
const NB_COLORS = ['#D8913C', '#C9B458', '#4FA3A5', '#8C7BC4', '#C0577F', '#7FB069'];

export class NebulaScreen extends Base {
  constructor(host: HTMLElement, api: ScreenApi) { super(host, api, '#C0577F'); }

  private get sel(): number { return this.api.local.band ?? 0; }
  private select(b: number) { if (b !== this.sel) { this.api.local.band = b; this.api.changed(); } }
  private pre(b: number) { return b < 4 ? `b${b + 1}_` : `d${b - 3}_`; }
  private bandOn(b: number) { return this.on(this.pre(b) + 'on'); }

  // eje vertical: nivel en dBFS (umbrales y espectro comparten escala)
  private readonly lo = -72;
  private yOf(db: number) { const top = 10, bot = this.H - 18; return top + (Math.max(this.lo, Math.min(0, db)) / this.lo) * (bot - top); }
  private dbOf(y: number) { const top = 10, bot = this.H - 18; return ((y - top) / (bot - top)) * this.lo; }
  private pxPerDb() { return (this.H - 28) / -this.lo; }

  private xovers() { return [this.v('xover1'), this.v('xover2'), this.v('xover3')]; }
  private edges(): number[] {
    const x = this.xovers();
    return [0, xOfF(x[0], this.W), xOfF(x[1], this.W), xOfF(x[2], this.W), this.W];
  }
  private dynSpan(b: number): [number, number] {
    const f = this.v(this.pre(b) + 'freq'), q = this.v(this.pre(b) + 'q');
    const half = Math.asinh(1 / (2 * q)) / Math.LN2;   // ancho de banda en octavas / 2
    return [xOfF(f * Math.pow(2, -half), this.W), xOfF(f * Math.pow(2, half), this.W)];
  }

  private hitTest(p: { x: number; y: number }): { kind: 'xo' | 'thr' | 'dyn' | 'band'; i: number } | null {
    // nodos dinamicos
    for (let d = 4; d < 6; d++) {
      if (!this.bandOn(d)) continue;
      const x = xOfF(this.v(this.pre(d) + 'freq'), this.W), y = this.yOf(this.v(this.pre(d) + 'thresh'));
      if (Math.hypot(x - p.x, y - p.y) < 14) return { kind: 'dyn', i: d };
    }
    // divisores de banda (franja de 8 px)
    const e = this.edges();
    for (let i = 1; i <= 3; i++) if (Math.abs(p.x - e[i]) < 7 && p.y < this.H - 20) return { kind: 'xo', i: i - 1 };
    const band = e.findIndex((x, i) => i < 4 && p.x >= x && p.x < e[i + 1]);
    if (band >= 0) {
      const y = this.yOf(this.v(this.pre(band) + 'thresh'));
      if (Math.abs(p.y - y) < 9) return { kind: 'thr', i: band };
      return { kind: 'band', i: band };
    }
    return null;
  }
  protected hover(p: { x: number; y: number }) { const h = this.hitTest(p); return !!h && h.kind !== 'band'; }

  protected down(e: PointerEvent, p: { x: number; y: number }) {
    const h = this.hitTest(p);
    if (!h) return;
    let lx = p.x, ly = p.y;
    if (h.kind === 'xo') {
      const id = `xover${h.i + 1}`;
      let x0 = this.edges()[h.i + 1];
      this.startDrag(e, [id], (x, _y, fine) => { x0 += (x - lx) * (fine ? 0.15 : 1); lx = x; this.setV(id, this.clampV(id, fOfX(x0, this.W))); });
      return;
    }
    this.select(h.i);
    if (h.kind === 'band') return;
    const tId = this.pre(h.i) + 'thresh';
    let y0 = this.yOf(this.v(tId));
    if (h.kind === 'thr') {
      this.startDrag(e, [tId], (_x, y, fine) => { y0 += (y - ly) * (fine ? 0.15 : 1); ly = y; this.setV(tId, this.clampV(tId, Math.round(this.dbOf(y0) * 10) / 10)); });
    } else {
      const fId = this.pre(h.i) + 'freq';
      let x0 = xOfF(this.v(fId), this.W);
      this.startDrag(e, [fId, tId], (x, y, fine) => {
        const k = fine ? 0.15 : 1;
        x0 += (x - lx) * k; y0 += (y - ly) * k; lx = x; ly = y;
        this.setV(fId, this.clampV(fId, fOfX(x0, this.W)));
        this.setV(tId, this.clampV(tId, Math.round(this.dbOf(y0) * 10) / 10));
      });
    }
  }

  protected onDbl(p: { x: number; y: number }) {
    const h = this.hitTest(p);
    if (h?.kind === 'dyn') { this.tap(this.pre(h.i) + 'on', 0); return; }
    if (h?.kind === 'thr' || h?.kind === 'xo') return;
    // doble toque en el fondo: la primera banda dinamica libre aparece ahi
    const d = [4, 5].find((b) => !this.bandOn(b));
    if (d === undefined) return;
    const ids = ['on', 'freq', 'thresh'].map((x) => this.pre(d) + x);
    ids.forEach((id) => this.api.gesture(id, true));
    this.setV(ids[1], this.clampV(ids[1], fOfX(p.x, this.W)));
    this.setV(ids[2], this.clampV(ids[2], Math.round(this.dbOf(p.y))));
    this.api.setPos(ids[0], 1);
    ids.forEach((id) => this.api.gesture(id, false));
    this.select(d);
  }

  protected onWheel(p: { x: number; y: number }, dir: number, fine: boolean) {
    const h = this.hitTest(p);
    const b = h && h.kind !== 'xo' ? h.i : this.sel;
    if (h && h.kind !== 'xo') this.select(b);
    // rueda: RANGE de la banda (en las dinamicas, sobre el nodo cambia el Q)
    const id = this.pre(b) + (h?.kind === 'dyn' ? 'q' : 'range');
    this.tap(id, Math.max(0, Math.min(1, this.api.pos(id) + dir * (fine ? 0.004 : 0.02))));
  }

  protected paint(g: CanvasRenderingContext2D, m: MeterView) {
    const fs = m.fs || 48000;
    const e = this.edges();
    const s = this.sel;
    const delta = (b: number) => (m.active ? m.extra[b] ?? 0 : 0);
    const solo = [0, 1, 2, 3, 4, 5].some((b) => this.on(this.pre(b) + 'solo') && this.bandOn(b));

    // bandas: fondo, apagadas rayadas, elegida resaltada
    for (let b = 0; b < 4; b++) {
      const x0 = e[b], x1 = e[b + 1];
      const silent = !this.bandOn(b) || (solo && !this.on(this.pre(b) + 'solo'));
      g.fillStyle = b === s ? hexA(NB_COLORS[b], 0.12) : silent ? 'rgba(0,0,0,0.35)' : 'rgba(255,255,255,0.012)';
      g.fillRect(x0, 0, x1 - x0, this.H);
    }
    this.gridF(g);
    g.font = FONT; g.textAlign = 'left'; g.textBaseline = 'middle';
    for (let d = 0; d >= this.lo; d -= 12) {
      const y = Math.round(this.yOf(d)) + 0.5;
      g.strokeStyle = GRID; g.beginPath(); g.moveTo(0, y); g.lineTo(this.W, y); g.stroke();
      if (d > this.lo) { g.fillStyle = DIM; g.fillText(String(d), 4, y + 8); }
    }
    this.spectrum(g, m, (db) => this.yOf(db));

    // umbral por banda + bloque de accion (cuelga del umbral al comprimir, sube al expandir)
    for (let b = 0; b < 4; b++) {
      const x0 = e[b] + 2, x1 = e[b + 1] - 2;
      if (x1 - x0 < 4) continue;
      const col = NB_COLORS[b], on = this.bandOn(b);
      const ty = this.yOf(this.v(this.pre(b) + 'thresh'));
      const d = delta(b);
      if (on && Math.abs(d) > 0.05) {
        const h = d * this.pxPerDb();
        g.fillStyle = hexA(d < 0 ? '#F1C36B' : '#7FB069', 0.55);
        g.fillRect(x0 + 6, d < 0 ? ty : ty + h, x1 - x0 - 12, Math.abs(h));
      }
      g.strokeStyle = on ? col : 'rgba(232,228,218,0.25)'; g.lineWidth = b === s ? 2.5 : 1.5;
      g.beginPath(); g.moveTo(x0, ty); g.lineTo(x1, ty); g.stroke();
      // asa del umbral
      const cx = (x0 + x1) / 2;
      g.fillStyle = on ? col : '#555'; g.fillRect(cx - 9, ty - 3, 18, 6);
      // nombre de la banda y su accion
      g.font = "700 12px 'Barlow Condensed', sans-serif"; g.textAlign = 'center'; g.textBaseline = 'top';
      g.fillStyle = on ? col : DIM;
      const name = NB_NAMES[b] + (this.on(this.pre(b) + 'solo') ? ' · S' : '');
      if (x1 - x0 > 40) g.fillText(name, cx, 12);
      if (on && x1 - x0 > 40) { g.fillStyle = INK; g.fillText(Math.abs(d) < 0.05 ? '0.0' : d.toFixed(1), cx, 26); }
    }
    // divisores de banda
    const xo = this.xovers();
    for (let i = 1; i <= 3; i++) {
      const x = Math.round(e[i]) + 0.5;
      g.strokeStyle = 'rgba(232,228,218,0.55)'; g.lineWidth = 1; g.setLineDash([3, 3]);
      g.beginPath(); g.moveTo(x, 0); g.lineTo(x, this.H - 18); g.stroke(); g.setLineDash([]);
      g.fillStyle = '#2a2927'; g.fillRect(x - 22, this.H - 36, 44, 15);
      g.strokeStyle = 'rgba(232,228,218,0.5)'; g.strokeRect(x - 22 + 0.5, this.H - 36 + 0.5, 43, 14);
      g.font = "600 11px 'Barlow Condensed', sans-serif"; g.fillStyle = INK; g.textAlign = 'center'; g.textBaseline = 'middle';
      g.fillText(freqText(xo[i - 1]).replace(' ', ''), x, this.H - 28);
    }
    // bandas dinamicas: campana (forma de su accion) + nodo en (frecuencia, umbral)
    for (let d = 4; d < 6; d++) {
      if (!this.bandOn(d)) continue;
      const p = this.pre(d), col = NB_COLORS[d];
      const f = this.v(p + 'freq'), q = this.v(p + 'q'), ty = this.yOf(this.v(p + 'thresh'));
      const act = delta(d) + this.v(p + 'gain');
      const [xa, xb] = this.dynSpan(d);
      g.fillStyle = hexA(col, d === s ? 0.18 : 0.1); g.fillRect(xa, 0, xb - xa, this.H - 18);
      if (Math.abs(act) > 0.05) {
        g.beginPath();
        CURVE_F.forEach((ff, i) => {
          const y = ty - toDb(bellMag(fs, f, q, act, ff)) * this.pxPerDb();
          const x = xOfF(ff, this.W);
          if (i) g.lineTo(x, y); else g.moveTo(x, y);
        });
        g.strokeStyle = '#F1C36B'; g.lineWidth = 2; g.stroke();
      }
      g.strokeStyle = col; g.lineWidth = 1.5; g.beginPath(); g.moveTo(xa, ty); g.lineTo(xb, ty); g.stroke();
      this.node(g, xOfF(f, this.W), ty, col, String(d - 3), d === s);
    }
  }

  protected chips(): Chip[] {
    const s = this.sel;
    const chips: Chip[] = NB_NAMES.map((n, b) => ({ label: n, on: b === s, dim: !this.bandOn(b), color: NB_COLORS[b], act: () => this.select(b) }));
    chips.push({ sep: true, label: '' });
    const p = this.pre(s);
    chips.push({ label: this.bandOn(s) ? 'ON' : 'OFF', on: this.bandOn(s), act: () => this.flip(p + 'on'), aria: L('Band on', 'Banda encendida') });
    chips.push({ label: 'SOLO', on: this.on(p + 'solo'), act: () => this.flip(p + 'solo') });
    chips.push({ right: true, label: L('AUTO REL', 'LIBERACIÓN AUTO'), on: this.on('auto'), act: () => this.flip('auto') });
    return chips;
  }

  protected readout(): string {
    const s = this.sel, p = this.pre(s);
    if (!this.bandOn(s)) return NB_NAMES[s] + L(' · OFF', ' · APAGADA') + (s >= 4 ? L(' — double-tap the screen to place it', ' — doble toque en la pantalla para colocarla') : '');
    const xo = this.xovers();
    const where = s < 4 ? `${freqText([20, ...xo][s])}–${freqText([...xo, 20000][s])}` : `${this.fmt(p + 'freq')} · Q ${this.v(p + 'q').toFixed(2)}`;
    const gain = Math.abs(this.v(p + 'gain')) > 0.05 ? `  ·  ${tr('GAIN')} ${this.fmt(p + 'gain')}` : '';
    return `${NB_NAMES[s]}  ·  ${where}  ·  ${tr('THRESH')} ${this.fmt(p + 'thresh')}  ·  ${tr('RANGE')} ${this.fmt(p + 'range')}  ·  ${L('ATK', 'ATQ')} ${this.fmt(p + 'attack')}  ·  ${L('REL', 'LIB')} ${this.fmt(p + 'release')}${gain}`;
  }
}

function hexA(hex: string, a: number) {
  const n = parseInt(hex.slice(1), 16);
  return `rgba(${(n >> 16) & 255},${(n >> 8) & 255},${n & 255},${a})`;
}

// =============================================================================================
// LYRA LY-3 · correccion de afinacion
// =============================================================================================
const NOTE_NAMES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];
const NOTE_IDS = ['n_c', 'n_cs', 'n_d', 'n_ds', 'n_e', 'n_f', 'n_fs', 'n_g', 'n_gs', 'n_a', 'n_as', 'n_b'];
export const SCALES: [string, number[]][] = [
  [L('CHROMATIC', 'CROMÁTICA'), [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11]],
  [L('MAJOR', 'MAYOR'), [0, 2, 4, 5, 7, 9, 11]],
  [L('MINOR', 'MENOR'), [0, 2, 3, 5, 7, 8, 10]],
  [L('HARMONIC MINOR', 'MENOR ARMÓNICA'), [0, 2, 3, 5, 7, 8, 11]],
  [L('MAJOR PENTATONIC', 'PENTATÓNICA MAYOR'), [0, 2, 4, 7, 9]],
  [L('MINOR PENTATONIC', 'PENTATÓNICA MENOR'), [0, 3, 5, 7, 10]],
  ['BLUES', [0, 3, 5, 6, 7, 10]]
];
const BLACK = [1, 3, 6, 8, 10];
const LY_SPAN = 14;   // semitonos visibles en el grafico
const LY_SECONDS = 6;

export class LyraScreen extends Base {
  private hist: { t: number; inp: number; out: number }[] = [];
  private center = 57;   // nota MIDI en el centro del grafico (se acomoda sola)

  constructor(host: HTMLElement, api: ScreenApi) { super(host, api, '#C77DD8'); }

  private mask() { let m = 0; NOTE_IDS.forEach((id, k) => { if (this.on(id)) m |= 1 << k; }); return m; }
  /** Tonalidad y escala que coinciden con las notas encendidas (o null si es una seleccion propia). */
  private match(): { key: number; scale: number } | null {
    const m = this.mask();
    if (m === 0xfff) return { key: this.api.local.key ?? 0, scale: 0 };
    const maskOf = (k: number, sc: number) => { let mm = 0; for (const iv of SCALES[sc][1]) mm |= 1 << ((k + iv) % 12); return mm; };
    // lo ultimo que se eligio en la pantalla gana (Do mayor y La menor usan las mismas notas)
    const lk = this.api.local.key, ls = this.api.local.scale;
    if (lk !== undefined && ls > 0 && maskOf(lk, ls) === m) return { key: lk, scale: ls };
    for (let sc = 1; sc < SCALES.length; sc++)
      for (let k = 0; k < 12; k++) {
        if (maskOf(k, sc) === m) return { key: k, scale: sc };
      }
    return null;
  }
  private apply(key: number, scale: number) {
    this.api.local.key = key; this.api.local.scale = scale;
    const set = new Set(SCALES[scale][1].map((iv) => (key + iv) % 12));
    NOTE_IDS.forEach((id, k) => { const want = set.has(k) ? 1 : 0; if ((this.on(id) ? 1 : 0) !== want) this.tap(id, want); });
    this.api.changed();
  }
  private midiOf(hz: number, ref: number) { return hz > 0 ? 69 + 12 * Math.log2(hz / ref) : NaN; }
  private noteName(m: number) { const r = Math.round(m); return NOTE_NAMES[((r % 12) + 12) % 12] + (Math.floor(r / 12) - 1); }

  private keysTop() { return this.H - 44; }

  protected chips(): Chip[] {
    const mt = this.match();
    const key = mt?.key ?? this.api.local.key ?? 0, scale = mt?.scale ?? -1;
    return [
      { label: `${L('KEY', 'TONO')} ${NOTE_NAMES[key]}`, aria: L('Key', 'Tonalidad'), options: NOTE_NAMES.map((n, k) => ({ label: n, on: k === key, act: () => this.apply(k, Math.max(0, scale)) })) },
      { label: scale >= 0 ? SCALES[scale][0] : L('CUSTOM', 'PERSONAL'), aria: L('Scale', 'Escala'), options: SCALES.map(([n], i) => ({ label: n, on: i === scale, act: () => this.apply(key, i) })) },
      { sep: true, label: '' },
      { label: L('RANGE ', 'RANGO ') + this.fmt('range'), aria: L('Voice range', 'Rango de voz'), options: this.optionsOf('range', ['LOW · 55-500 Hz', 'MID · 75-900 Hz', 'HIGH · 140-1400 Hz'].map((s) => tr(s, 'lyra'))) }
    ];
  }

  protected readout(): string {
    const m = this.api.meters();
    const ref = m.extra[4] || 440;
    const inp = this.midiOf(m.extra[0] ?? 0, ref);
    if (!m.active) return L('OFF', 'APAGADO');
    if (!isFinite(inp)) return L('NO NOTE', 'SIN NOTA');
    const tgt = m.extra[2] ?? -1;
    const dev = (inp - Math.round(inp)) * 100;
    const corr = m.extra[3] ?? 0;
    return `${L('INPUT', 'ENTRADA')} ${this.noteName(inp)} ${dev >= 0 ? '+' : ''}${dev.toFixed(0)} ct  →  ${tgt >= 0 ? this.noteName(tgt) : '—'}  ·  ${L('CORRECTION', 'CORRECCIÓN')} ${corr >= 0 ? '+' : ''}${corr.toFixed(0)} ct`;
  }

  protected paint(g: CanvasRenderingContext2D, m: MeterView) {
    const now = performance.now() / 1000;
    const ref = m.extra[4] || 440;
    const inp = m.active ? this.midiOf(m.extra[0] ?? 0, ref) : NaN;
    const out = m.active ? this.midiOf(m.extra[1] ?? 0, ref) : NaN;
    this.hist.push({ t: now, inp, out });
    while (this.hist.length && this.hist[0].t < now - LY_SECONDS) this.hist.shift();
    // el grafico sigue a la voz sin saltar
    const recent = this.hist.filter((h) => isFinite(h.out)).slice(-30);
    if (recent.length) {
      const avg = recent.reduce((a, h) => a + h.out, 0) / recent.length;
      if (Math.abs(avg - this.center) > LY_SPAN * 0.3) this.center += (avg - this.center) * 0.08;
    }
    const top = 6, bottom = this.keysTop() - 6, left = 34;
    const yOf = (mm: number) => bottom - ((mm - (this.center - LY_SPAN / 2)) / LY_SPAN) * (bottom - top);
    const mask = this.mask() || 0xfff;
    const target = m.active ? (m.extra[2] ?? -1) : -1;

    // filas de semitonos: notas habilitadas resaltadas
    g.font = FONT; g.textBaseline = 'middle'; g.textAlign = 'right';
    for (let mm = Math.floor(this.center - LY_SPAN / 2); mm <= Math.ceil(this.center + LY_SPAN / 2); mm++) {
      const y = yOf(mm); if (y < top - 4 || y > bottom + 4) continue;
      const pc = ((mm % 12) + 12) % 12, allowed = (mask >> pc) & 1;
      const h = (bottom - top) / LY_SPAN;
      if (allowed) { g.fillStyle = mm === target ? hexA('#C77DD8', 0.22) : 'rgba(232,228,218,0.045)'; g.fillRect(left, y - h / 2, this.W - left, h); }
      g.strokeStyle = pc === 0 ? GRID2 : GRID; g.lineWidth = 1;
      g.beginPath(); g.moveTo(left, Math.round(y) + 0.5); g.lineTo(this.W, Math.round(y) + 0.5); g.stroke();
      g.fillStyle = allowed ? INK : DIM;
      g.fillText(this.noteName(mm), left - 6, y);
    }
    // curvas: entrada (tenue) y salida (color)
    const xOf = (t: number) => left + ((t - (now - LY_SECONDS)) / LY_SECONDS) * (this.W - left);
    const curve = (key: 'inp' | 'out', color: string, w: number) => {
      g.strokeStyle = color; g.lineWidth = w; g.lineJoin = 'round';
      g.beginPath(); let pen = false;
      for (const h of this.hist) {
        const v = h[key];
        if (!isFinite(v)) { pen = false; continue; }
        const x = xOf(h.t), y = yOf(v);
        if (pen) g.lineTo(x, y); else { g.moveTo(x, y); pen = true; }
      }
      g.stroke();
    };
    g.save(); g.beginPath(); g.rect(left, top - 2, this.W - left, bottom - top + 4); g.clip();
    curve('inp', 'rgba(232,228,218,0.45)', 1.5);
    curve('out', '#C77DD8', 2.5);
    g.restore();

    // teclado de una octava: tocar una tecla enciende o apaga esa nota
    const kt = this.keysTop(), kw = (this.W - 12) / 12;
    for (let k = 0; k < 12; k++) {
      const x = 6 + k * kw, on = (mask >> k) & 1, black = BLACK.includes(k);
      const lit = target >= 0 && ((target % 12) + 12) % 12 === k;
      g.fillStyle = on ? (black ? '#5b4a63' : '#d9cfe0') : (black ? '#1a1719' : '#3a3639');
      if (lit) g.fillStyle = '#C77DD8';
      g.beginPath(); g.roundRect(x + 2, kt + 4, kw - 4, 34, 3); g.fill();
      g.fillStyle = on && !black && !lit ? '#1b1a18' : INK;
      g.font = "700 12px 'Barlow Condensed', sans-serif"; g.textAlign = 'center'; g.textBaseline = 'middle';
      g.fillText(NOTE_NAMES[k], x + kw / 2, kt + 21);
    }
  }

  protected down(_e: PointerEvent, p: { x: number; y: number }) {
    if (p.y < this.keysTop()) return;
    const k = Math.floor((p.x - 6) / ((this.W - 12) / 12));
    if (k >= 0 && k < 12) this.flip(NOTE_IDS[k]);
  }
  protected hover(p: { x: number; y: number }) { return p.y >= this.keysTop(); }
  protected onDbl() {}
  protected onWheel() {}
}

export function createScreen(kind: string, host: HTMLElement, api: ScreenApi): Screen | null {
  if (kind === 'lyra') return new LyraScreen(host, api);
  if (kind === 'pulsar') return new PulsarScreen(host, api);
  if (kind === 'nebula') return new NebulaScreen(host, api);
  return null;
}
