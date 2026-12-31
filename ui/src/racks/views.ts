// Cada equipo: su plantilla del prototipo + renderVals() portado, alimentado por parametros y medidores reales.
import type { MeterView } from '../meters';
import { RackSpec, ParamSpec, specFor, toValue, indexAt, isOffAt } from '../spec';

import { L, lang, raw, tr, trParam } from '../i18n';
import { FLARE_ERR } from '../texts';

import tMain from '../templates/Main.dc.html?raw';
import tZenith from '../templates/Zenith.dc.html?raw';
import tHorizon from '../templates/Horizon.dc.html?raw';
import tCorona from '../templates/Corona.dc.html?raw';
import tTwilight from '../templates/Twilight.dc.html?raw';
import tEclipse from '../templates/Eclipse.dc.html?raw';
import tFlare from '../templates/Flare.dc.html?raw';
import tMeridian from '../templates/Meridian.dc.html?raw';
import tAurora from '../templates/Aurora.dc.html?raw';
import tHalo from '../templates/Halo.dc.html?raw';
import tLumen from '../templates/Lumen.dc.html?raw';
import tDusk from '../templates/Dusk.dc.html?raw';
import tPrism from '../templates/Prism.dc.html?raw';
import tEquinox from '../templates/Equinox.dc.html?raw';
import tNebula from '../templates/Nebula.dc.html?raw';
import tPulsar from '../templates/Pulsar.dc.html?raw';
import tEmber from '../templates/Ember.dc.html?raw';
import tComet from '../templates/Comet.dc.html?raw';
import tParallax from '../templates/Parallax.dc.html?raw';
import tOrbit from '../templates/Orbit.dc.html?raw';
import tNova from '../templates/Nova.dc.html?raw';
import tGemini from '../templates/Gemini.dc.html?raw';
import tVulcan from '../templates/Vulcan.dc.html?raw';
import tUmbra from '../templates/Umbra.dc.html?raw';
import tNimbus from '../templates/Nimbus.dc.html?raw';
import tLyra from '../templates/Lyra.dc.html?raw';
import tVega from '../templates/Vega.dc.html?raw';
import tQuasar from '../templates/Quasar.dc.html?raw';
import tSirius from '../templates/Sirius.dc.html?raw';

export interface FileView { label: string; file: string; detail: string }
export interface Ctx {
  spec: RackSpec;
  pos(id: string): number;
  m: MeterView;
  files?: { amp?: FileView; ir?: FileView };
  /** Estado propio del panel (banda elegida en las pantallas tactiles); sobrevive al desmontaje. */
  local: Record<string, any>;
}
export interface RackView {
  key: string; html: string; u: 1 | 2 | 3;
  /** Equipos con pantalla tactil (3U): tipo de pantalla que se monta en [data-screen]. */
  screen?: 'nebula' | 'pulsar' | 'lyra';
  patch?: (html: string) => string; render(c: Ctx): Record<string, any>;
}

const ON = '#EEEAE2', DIM = '#8f8676';
const UP = { rot: 'matrix(1 0 0 1 0 0)', shadow: 'translate(0 0)', tip: 'translate(0 0)' };
const DN = { rot: 'matrix(1 0 0 -1 0 56)', shadow: 'translate(0 22)', tip: 'translate(0 22)' };
export const TAB2U: [number, number][] = [[-20, -48], [-10, -30], [-7, -21], [-5, -12], [-3, -2], [-2, 6], [-1, 14], [0, 23], [1, 31], [2, 39], [3, 48]];
export const TAB1U: [number, number][] = [[-20, -45], [-10, -22], [-6, -6], [-3, 12], [-1, 32], [0, 45]];
export const SEL_ANGLES: Record<number, number[]> = { 2: [-40, 40], 3: [-48, 0, 48], 4: [-66, -22, 22, 66] };

export function needle(v: number, tab: [number, number][]): number {
  if (v <= tab[0][0]) return tab[0][1];
  for (let i = 0; i < tab.length - 1; i++) {
    const a = tab[i], b = tab[i + 1];
    if (v >= a[0] && v <= b[0]) return a[1] + ((v - a[0]) / (b[0] - a[0])) * (b[1] - a[1]);
  }
  return tab[tab.length - 1][1];
}

const lampL = (c: string) => ({ bg: c, glow: 'inset 0 1px 0 rgba(255,255,255,0.35), inset 0 -1px 0 rgba(0,0,0,0.3)' });
const offL = { bg: '#2a2520', glow: 'inset 0 1px 0 rgba(255,255,255,0.06)' };
/** Barra de nivel de 20 LEDs (-40…0 dB, 2 dB cada uno), con retencion de pico. */
export function bar(level: number, hold = -100) {
  const holdDb = hold > -39 ? Math.min(0, -40 + 2 * Math.floor((hold + 41) / 2)) : NaN;
  return Array.from({ length: 20 }, (_, i) => {
    const db = -40 + (i + 1) * 2;
    if (!(db <= level + 1 || db === holdDb)) return offL;
    if (db > -6) return lampL('#C9412F');
    if (db > -18) return lampL('#DE9A3A');
    return lampL('#D9C27A');
  });
}
export const grBar = (gr: number) => Array.from({ length: 20 }, (_, i) => (i < Math.round(gr) ? lampL('#DE9A3A') : offL));

function param(c: Ctx, id: string): ParamSpec {
  const p = c.spec.params.find((q) => q.id === id);
  if (!p) throw new Error(`${c.spec.key}: falta el parametro ${id}`);
  return p;
}
const on = (c: Ctx, id: string) => c.pos(id) >= 0.5;
const idx = (c: Ctx, id: string) => indexAt(param(c, id), c.pos(id));
const val = (c: Ctx, id: string) => toValue(param(c, id), c.pos(id));

export function kn(c: Ctx, id: string, name?: string) {
  const p = param(c, id), l = p.labels;
  return { name: name ?? p.name, ctl: id, deg: -135 + c.pos(id) * 270, l0: l[0], l1: l[1], l2: l[2], l3: l[3], l4: l[4] };
}
export function tg(c: Ctx, id: string, name?: string, aria?: string) {
  const up = on(c, id);
  return { name: name ?? param(c, id).name, ctl: id, pressed: up ? 'true' : 'false', aria: aria ?? name ?? param(c, id).name, ...(up ? UP : DN) };
}
/** Interruptor de dos posiciones con nombres arriba/abajo (SHLF/BELL, Q HI/Q LO). */
function sw2(c: Ctx, id: string, aria: string, top: string, bot: string) {
  const up = on(c, id);
  return { aria, top, bot, ctl: id, pressed: up ? 'true' : 'false', ...(up ? UP : DN), topInk: up ? ON : DIM, botInk: up ? DIM : ON };
}
/** Selector rotativo: angulo y tinta de cada posicion. */
export function selv(c: Ctx, id: string, angles?: number[]) {
  const p = param(c, id), i = idx(c, id), n = p.options.length;
  const a = angles ?? SEL_ANGLES[n] ?? SEL_ANGLES[3];
  const o: Record<string, any> = { ctl: id, deg: a[i], index: i, aria: `${trParam(p.name, c.spec.key)}: ${p.options[i]}` };
  p.options.forEach((_, j) => { o['c' + j] = j === i ? ON : DIM; });
  return o;
}
/** Estado del POWER y del toggle VU/LED, comun a todos los equipos (los usa la preparacion de plantillas). */
function common(c: Ctx) {
  const pw = on(c, 'power');
  const digital = c.spec.params.some((p) => p.id === 'meter_mode') && idx(c, 'meter_mode') === 1;   // Nebula/Pulsar no tienen VU
  return {
    accent: '#D8913C',
    __power: { ctl: 'power', pressed: pw ? 'true' : 'false', ...(pw ? UP : DN), lamp: pw ? '#d58a2e' : '#5a3a16' },
    __meter: { ctl: 'meter_mode', pressed: digital ? 'true' : 'false' },
    isAnalog: !digital, isDigital: digital,
    meterPressed: digital ? 'true' : 'false',
    meterRot: digital ? DN.rot : UP.rot, meterShadow: digital ? DN.shadow : UP.shadow, meterTip: digital ? DN.tip : UP.tip,
    vuInk: digital ? DIM : ON, ledInk: digital ? ON : DIM,
    digital
  };
}
const fmtLevel = (v: number) => (v <= -59.9 ? '' : (v > 0.05 ? '+' : '') + v.toFixed(1));
const fmtGr = (gr: number, active: boolean) => (!active ? '' : (gr < 0.05 ? '' : '-') + Math.max(0, gr).toFixed(1));
const mx = (a: number[]) => Math.max(a[0], a[1]);

/** Medidor IN/OUT segun el selector METER (o fijo). */
function levelMeter(c: Ctx, src: 'in' | 'out') {
  const m = c.m;
  const vu = src === 'in' ? mx(m.vuIn) : mx(m.vuOut);
  const led = src === 'in' ? m.ledIn : m.ledOut, hold = src === 'in' ? m.holdIn : m.holdOut;
  return { vu, led, hold, text: m.active ? fmtLevel(src === 'in' ? m.inText : m.outText) : '' };
}

// ---------------------------------------------------------------------------
const solstice: RackView = {
  key: 'solstice', html: tMain, u: 2,
  render(c) {
    const m = c.m, mode = idx(c, 'meter');   // GR / IN / OUT
    const v = mode === 0 ? -m.grVu : mode === 1 ? mx(m.vuIn) : mx(m.vuOut);
    return {
      ...common(c), __sel_meter: selv(c, 'meter'),
      needleT: `rotate(${needle(Math.min(3, v), TAB2U).toFixed(2)} 150 200)`,
      grText: fmtGr(m.grText, m.active), grSegs: grBar(m.grLed), outSegs: bar(mx(m.ledOut), mx(m.holdOut)),
      knobs: ['threshold', 'ratio', 'attack', 'release', 'makeup', 'mix'].map((id) => kn(c, id)),
      toggles: [tg(c, 'in', L('IN', 'ACTIVO')), ...['ext_sc', 'hpf', 'auto'].map((id) => tg(c, id))]
    };
  }
};

const zenith: RackView = {
  key: 'zenith', html: tZenith, u: 1,
  render(c) {
    const m = c.m;
    const level = mx(m.ledOut);
    const leds = Array.from({ length: 24 }, (_, i) => {
      const db = -24 + i + 1;
      if (db > level + 0.5) return offL;
      if (db > -3) return lampL('#C9412F');
      if (db > -12) return lampL('#DE9A3A');
      return lampL('#D9C27A');
    });
    return {
      ...common(c),
      needleT: `rotate(${needle(-m.grVu, TAB1U).toFixed(2)} 150 205)`,
      grText: fmtGr(m.grText, m.active), grSegs: grBar(m.grLed), leds,
      knobs: ['input', 'ceiling', 'release'].map((id) => kn(c, id)),
      toggles: ['true_pk', 'link', 'auto', 'dither'].map((id) => tg(c, id))
    };
  }
};

function stereoLevel(c: Ctx, src: 'in' | 'out') {
  const lm = levelMeter(c, src);
  return {
    needleT: `rotate(${needle(Math.min(3, lm.vu), TAB2U).toFixed(2)} 150 200)`,
    grText: lm.text, lSegs: bar(lm.led[0], lm.hold[0]), rSegs: bar(lm.led[1], lm.hold[1])
  };
}

const horizon: RackView = {
  key: 'horizon', html: tHorizon, u: 2,
  render(c) {
    const band = (name: string, g: string, f: string, swId: string, aria: string, top: string, bot: string) =>
      ({ name, gain: kn(c, g), freq: kn(c, f), sw: sw2(c, swId, aria, top, bot) });
    return {
      ...common(c), __sel_meter: selv(c, 'meter'), __eq_in: tg(c, 'eq_in'),
      ...stereoLevel(c, idx(c, 'meter') === 0 ? 'in' : 'out'),
      filters: [kn(c, 'hpf'), kn(c, 'lpf')],
      bands: [
        band('LOW', 'low_gain', 'low_freq', 'low_shape', 'Low band shelf or bell', 'SHLF', 'BELL'),
        band('LO-MID', 'lomid_gain', 'lomid_freq', 'lomid_q', 'Low-mid Q high or low', 'Q HI', 'Q LO'),
        band('HI-MID', 'himid_gain', 'himid_freq', 'himid_q', 'High-mid Q high or low', 'Q HI', 'Q LO'),
        band('HIGH', 'high_gain', 'high_freq', 'high_shape', 'High band shelf or bell', 'SHLF', 'BELL')
      ],
      outKnob: kn(c, 'output')
    };
  }
};

const corona: RackView = {
  key: 'corona', html: tCorona, u: 2,
  render(c) {
    return {
      ...common(c), __sel_meter: selv(c, 'meter'), __sel_type: selv(c, 'type'),
      ...stereoLevel(c, idx(c, 'meter') === 0 ? 'in' : 'out'),
      typeDeg: selv(c, 'type').deg,
      bigKnobs: ['predelay', 'decay', 'size', 'mix'].map((id) => kn(c, id)),
      smallKnobs: ['lo_cut', 'hi_cut', 'damp', 'width'].map((id) => kn(c, id)),
      toggles: ['mod', 'freeze', 'mono_lo', 'wet'].map((id) => tg(c, id))
    };
  }
};

function monoOut(c: Ctx) {
  const lm = levelMeter(c, 'out');
  return { needleT: `rotate(${needle(Math.min(0, lm.vu), TAB1U).toFixed(2)} 150 205)`, grText: lm.text, grSegs: bar(mx(lm.led), mx(lm.hold)) };
}
function grMeter1U(c: Ctx) {
  const m = c.m;
  return { needleT: `rotate(${needle(-m.grVu, TAB1U).toFixed(2)} 150 205)`, grText: fmtGr(m.grText, m.active), grSegs: grBar(m.grLed) };
}

const twilight: RackView = {
  key: 'twilight', html: tTwilight, u: 1,
  render(c) {
    return {
      ...common(c), ...monoOut(c), __sel_div: selv(c, 'div'), divDeg: selv(c, 'div').deg,
      knobs: ['time', 'feedback', 'wow', 'tone', 'mix'].map((id) => kn(c, id)),
      toggles: [tg(c, 'sync'), tg(c, 'ppong'), tg(c, 'tape'), tg(c, 'wet')]
    };
  }
};

const eclipse: RackView = {
  key: 'eclipse', html: tEclipse, u: 1,
  render(c) {
    return {
      ...common(c), ...grMeter1U(c), __sel_mode: selv(c, 'mode'), modeDeg: selv(c, 'mode').deg,
      knobs: ['threshold', 'range', 'attack', 'hold', 'release'].map((id) => kn(c, id)),
      toggles: ['ext_key', 'sc_hpf', 'flip', 'look'].map((id) => tg(c, id))
    };
  }
};

const dusk: RackView = {
  key: 'dusk', html: tDusk, u: 1,
  render(c) {
    return {
      ...common(c), ...grMeter1U(c), __sel_band: selv(c, 'band'), modeDeg: selv(c, 'band').deg,
      knobs: ['freq', 'threshold', 'range', 'mix'].map((id) => kn(c, id)),
      toggles: ['listen', 'link', 'look'].map((id) => tg(c, id))
    };
  }
};

const aurora: RackView = {
  key: 'aurora', html: tAurora, u: 1,
  render(c) {
    const s = selv(c, 'type', [-62, -22, 22, 62]);
    return {
      ...common(c), ...monoOut(c), __sel_type: s, typeDeg: s.deg,
      knobs: ['rate', 'depth', 'feedback', 'tone', 'mix'].map((id) => kn(c, id)),
      toggles: ['sync', 'stereo', 'vintage', 'wet'].map((id) => tg(c, id))
    };
  }
};

const halo: RackView = {
  key: 'halo', html: tHalo, u: 1,
  render(c) {
    return {
      ...common(c), ...monoOut(c),
      knobs: ['gain', 'pan', 'width', 'mono_bass'].map((id) => kn(c, id)),
      toggles: ['phase_l', 'phase_r', 'mono', 'swap'].map((id) => tg(c, id))
    };
  }
};

// Flare: bahias de cartucho con el archivo cargado (o vacias: "INSERT .NAM" / "INSERT .WAV")
function cartridgePatch(html: string, which: 'amp' | 'ir', ariaPrefix: string, tag: string, emptyText: string): string {
  const start = html.indexOf(`<button aria-label="${ariaPrefix}`);
  const end = html.indexOf('</button>', start) + '</button>'.length;
  const btn = html.slice(start, end);
  const open = btn.slice(0, btn.indexOf('>') + 1)
    .replace(/aria-label="[^"]*"/, `aria-label="{{${which}.aria}}" data-ctl="${which}" data-kind="cart"`);
  const inner = btn.slice(btn.indexOf('>') + 1, btn.length - '</button>'.length);
  // los textos largos se recortan con "…" dentro de la etiqueta crema (el nombre completo queda en el title)
  const clip = 'overflow: hidden; text-overflow: ellipsis; min-width: 0; max-width: 100%';
  const filled = inner
    .replace(/(<span style="display: flex; align-items: center; gap: 8px)"/, `$1; min-width: 0; max-width: 100%"`)
    .replace(new RegExp(`(>${tag}</span><span style=")([^"]*)(">)[^<]*(</span>)`), `$1$2; ${clip}" title="{{${which}.title}}$3{{${which}.label}}$4`)
    .replace(/(<span style="font-size: 11px; font-weight: 500;[^"]*color: )#5a4c3a([^"]*)"(>)[^<]*(<\/span>)/, `$1{{${which}.detailInk}}$2; ${clip}" title="{{${which}.detailTitle}}"$3{{${which}.detail}}$4`);
  if (!filled.includes(`{{${which}.label}}`) || !filled.includes(`{{${which}.detail}}`)) throw new Error(`flare: no se pudo adaptar el cartucho ${which}`);
  const empty = `<span style="position: absolute; left: 0px; top: 0px; width: 100%; height: 100%; display: flex; align-items: center; justify-content: center; font-size: 14px; font-weight: 700; letter-spacing: 0.22em; color: #8f8676">${emptyText}</span>`;
  return html.slice(0, start) + open + `<sc-if value="{{${which}.loaded}}">${filled}</sc-if><sc-if value="{{${which}.empty}}">${empty}</sc-if></button>` + html.slice(end);
}

const flare: RackView = {
  key: 'flare', html: tFlare, u: 2,
  patch: (h) => cartridgePatch(cartridgePatch(h, 'amp', 'Amp model cartridge', 'NAM', 'INSERT .NAM'), 'ir', 'Cabinet IR cartridge', 'IR', 'INSERT .WAV'),
  render(c) {
    const cart = (f: FileView | undefined, kind: string) => {
      const loaded = !!f && !!f.file;
      const err = loaded && /^ERROR/i.test(f!.detail ?? '');
      const loading = loaded && f!.detail === '...';
      // con error se muestra solo el motivo (en rojo); el nombre del archivo queda en el title
      const why = (f?.detail ?? '').replace(/^ERROR:\s*/i, '').toUpperCase(), errText = FLARE_ERR[why]?.[lang === 'es' ? 1 : 0] ?? why;
      const detail = !loaded ? '' : err ? '⚠ ' + errText : loading ? L('LOADING…', 'CARGANDO…') : [f!.file, f!.detail].filter(Boolean).join(' · ');
      return {
        loaded, empty: !loaded, label: raw(loaded ? f!.label : ''), title: raw(loaded ? `${f!.label} — ${f!.file}` : ''),
        detail: raw(detail), detailTitle: raw(loaded ? [f!.file, err ? errText : f!.detail].filter(Boolean).join(' · ') : ''), detailInk: err ? '#b3361f' : '#5a4c3a',
        aria: raw(loaded ? `${kind}: ${f!.label}${err ? ' (' + errText + ')' : ''}` : `${kind}: ${L('empty', 'vacío')}`)
      };
    };
    return {
      ...common(c), __sel_meter: selv(c, 'meter'),
      ...stereoLevel(c, idx(c, 'meter') === 0 ? 'in' : 'out'),
      amp: cart(c.files?.amp, L('Amp model cartridge', 'Cartucho de modelo de ampli')), ir: cart(c.files?.ir, L('Cabinet IR cartridge', 'Cartucho de IR de gabinete')),
      bigKnobs: ['gain', 'master'].map((id) => kn(c, id)),
      smallKnobs: ['bass', 'mid', 'treble', 'presence'].map((id) => kn(c, id)),
      toggles: ['gate', 'bright', 'ir', 'tight'].map((id) => tg(c, id))
    };
  }
};

const NOTE_NAMES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];
const meridian: RackView = {
  key: 'meridian', html: tMeridian, u: 1,
  patch: (h) => h.replace('<span style="color: #E39B3A">E</span>', '<span style="color: #E39B3A">{{noteText}}</span>')
                 .replace('+3¢ · 440 Hz', '{{tuneText}}'),
  render(c) {
    const e = c.m.extra, valid = c.m.active && e[2] > 0.5;
    const cents = valid ? Math.max(-50, Math.min(50, e[0])) : 0;
    const note = valid ? Math.round(e[1]) : -1;
    const pos = Math.round(cents / 5) + 10;
    const tuneSegs = Array.from({ length: 21 }, (_, i) => {
      if (i === 10) return valid && Math.abs(cents) <= 3 ? lampL('#F6EBD2') : { bg: '#3a352d', glow: 'none' };
      if (valid && i === pos) return lampL(Math.abs(i - 10) > 4 ? '#C9412F' : '#DE9A3A');
      return offL;
    });
    const noteLeds = NOTE_NAMES.map((name, i) => (i === note
      ? { name, ink: ON, bg: '#DE9A3A', glow: 'inset 0 1px 0 rgba(255,255,255,0.35)' }
      : { name, ink: DIM, bg: '#2a2520', glow: 'inset 0 1px 0 rgba(255,255,255,0.06)' }));
    const cal = Math.round(val(c, 'cal'));
    const cTxt = valid ? (cents >= 0 ? '+' : '') + Math.round(cents) + '¢' : '--¢';
    return {
      ...common(c), __sel_mode: selv(c, 'mode'), modeDeg: selv(c, 'mode').deg,
      needleT: `rotate(${((cents / 50) * 36).toFixed(2)} 225 250)`,
      tuneSegs, noteLeds, noteText: valid ? NOTE_NAMES[note] : '', tuneText: `${cTxt} · ${cal} Hz`,
      knobs: [kn(c, 'cal')],
      toggles: [tg(c, 'mute'), tg(c, 'thru')]
    };
  }
};

const LU_TAB: [number, number][] = [[-18, -45], [-12, -27], [-6, -9], [-3, 0], [0, 12], [3, 45]];
const lumen: RackView = {
  key: 'lumen', html: tLumen, u: 1,
  render(c) {
    const e = c.m.extra, act = c.m.active;
    const target = [-23, -16, -14][idx(c, 'target')];
    const has = (v: number) => act && isFinite(v) && v > -69.9;
    const rel = (v: number) => (has(v) ? Math.max(-18, Math.min(3, v - target)) : -18);
    const fmt = (v: number, d = 1) => (has(v) ? (v > 0 ? '+' : '') + v.toFixed(d) : '');
    const s = selv(c, 'target');
    return {
      ...common(c), __sel_target: s, targetDeg: s.deg,
      needleM: `rotate(${needle(rel(e[0]), LU_TAB).toFixed(2)} 150 205)`,
      needleS: `rotate(${needle(rel(e[1]), LU_TAB).toFixed(2)} 150 205)`,
      needleC: `rotate(${((act ? e[5] ?? 0 : 0) * 45).toFixed(2)} 150 205)`,
      intText: fmt(e[2]), stText: fmt(e[1]), tpText: act && e[4] > -99 ? fmt(e[4]) : '',
      lraText: act && e[3] > 0 ? e[3].toFixed(1) : '',
      toggles: [tg(c, 'run'), tg(c, 'reset'), tg(c, 'true_pk')]
    };
  }
};

// ---------------------------------------------------------------------------
// Prism y Equinox (nodos SPLIT y MIX)
const prism: RackView = {
  key: 'prism', html: tPrism, u: 2,
  render(c) {
    const mode = idx(c, 'mode');   // 0 full, 1 band, 2 lr, 3 ms
    const swap = on(c, 'swap');
    const hz = val(c, 'freq');
    const fTxt = hz >= 1000 ? (hz / 1000).toFixed(hz >= 10000 ? 0 : 1) + ' kHz' : Math.round(hz) + ' Hz';
    const order = [2, 4, 8][idx(c, 'slope')] ?? 4;
    const X = (f: number) => 12 + (200 * Math.log10(f / 20)) / 3;
    const curve = (hp: boolean) => {
      let d = '';
      for (let i = 0; i <= 60; i++) {
        const f = 20 * Math.pow(1000, i / 60);
        const r = hp ? hz / f : f / hz;
        const db = -10 * Math.log10(1 + Math.pow(r, 2 * order));
        const y = Math.min(88, 20 - db * (68 / 36));
        d += (i ? 'L' : 'M') + X(f).toFixed(1) + ' ' + y.toFixed(1) + ' ';
      }
      return d;
    };
    const fx = X(hz);
    const sA = swap ? 'B' : 'A', sB = swap ? 'A' : 'B';
    const route = ([
      [L('FULL SIGNAL', 'SEÑAL COMPLETA'), L('FULL SIGNAL', 'SEÑAL COMPLETA'), L('PARALLEL COPY', 'COPIA EN PARALELO')], null,
      [L('LEFT CHANNEL', 'CANAL IZQUIERDO'), L('RIGHT CHANNEL', 'CANAL DERECHO'), L('SPLITS BY CHANNEL', 'DIVIDE POR CANAL')],
      [raw(L('MID · CENTER', 'MID · CENTRO')), raw(L('SIDE · WIDTH', 'SIDE · LADOS')), L('SPLITS MID / SIDE', 'DIVIDE MID / SIDE')]
    ] as (string[] | null)[])[mode];
    const rA = route ? (swap ? route[1] : route[0]) : '', rB = route ? (swap ? route[0] : route[1]) : '';
    const band = mode === 1;
    const lm = levelMeter(c, 'in');
    return {
      ...common(c),
      mode: selv(c, 'mode', [-66, -22, 22, 66]), slope: selv(c, 'slope', [-50, 0, 50]),
      swap: tg(c, 'swap', undefined, L('Swap path A and path B', 'Intercambiar camino A y camino B')),
      freq: kn(c, 'freq'), trim: kn(c, 'trim'), sendA: kn(c, 'send_a'), sendB: kn(c, 'send_b'),
      phaseA: tg(c, 'phase_a', undefined, L('Invert phase of send A', 'Invertir fase del envío A')),
      phaseB: tg(c, 'phase_b', undefined, L('Invert phase of send B', 'Invertir fase del envío B')),
      xoOp: band ? 1 : 0.38,
      xoNote: band ? L('CROSSOVER ', 'CORTE ') + fTxt + ' · ' + order * 6 + ' dB/OCT' : L('BAND MODE ONLY', 'SOLO EN MODO BANDA'),
      win: {
        band, flat: !band,
        aria: band ? L(`Crossover at ${fTxt}: lows to path ${sA}, highs to path ${sB}`, `Crossover en ${fTxt}: graves al camino ${sA}, agudos al camino ${sB}`)
          : L(`Path A: ${rA.toLowerCase()}. Path B: ${rB.toLowerCase()}`, `Camino A: ${rA.toLowerCase()}. Camino B: ${rB.toLowerCase()}`),
        dA: curve(false), dB: curve(true), fx: fx.toFixed(1), fText: fTxt,
        tx: (fx > 150 ? fx - 6 : fx + 6).toFixed(1), anchor: fx > 150 ? 'end' : 'start',
        lA: sA + L(' · LOWS', ' · GRAVES'), lB: L('HIGHS · ', 'AGUDOS · ') + sB, title: route ? route[2] : '', rA, rB
      },
      needleT: `rotate(${needle(Math.min(0, lm.vu), TAB1U).toFixed(2)} 150 205)`,
      grText: lm.text, grSegs: bar(mx(lm.led), mx(lm.hold))
    };
  }
};

const equinox: RackView = {
  key: 'equinox', html: tEquinox, u: 2,
  render(c) {
    const strip = (x: 'a' | 'b', X: string) => ({
      level: kn(c, 'level_' + x), pan: kn(c, 'pan_' + x), align: kn(c, 'align_' + x),
      phase: tg(c, 'phase_' + x, undefined, L('Invert phase of path ', 'Invertir fase del camino ') + X),
      mute: tg(c, 'mute_' + x, undefined, L('Mute path ', 'Silenciar camino ') + X),
      solo: tg(c, 'solo_' + x, undefined, L('Solo path ', 'Solo del camino ') + X)
    });
    const lm = levelMeter(c, 'out');
    return {
      ...common(c), sa: strip('a', 'A'), sb: strip('b', 'B'), bal: kn(c, 'balance'),
      needleT: `rotate(${needle(Math.min(0, lm.vu), TAB1U).toFixed(2)} 150 205)`,
      grText: lm.text, grSegs: bar(mx(lm.led), mx(lm.hold))
    };
  }
};

// ---------------------------------------------------------------------------
// Nebula NB-6 y Pulsar PS-8: pantalla tactil + perillas fisicas para la banda elegida en la pantalla
const NB_NAMES = ['LOW', 'LO-MID', 'HI-MID', 'HIGH', 'DYN 1', 'DYN 2'].map((s) => tr(s));
const nebula: RackView = {
  key: 'nebula', html: tNebula, u: 3, screen: 'nebula',
  render(c) {
    const b = c.local.band ?? 0;
    const pre = b < 4 ? `b${b + 1}_` : `d${b - 3}_`;
    const n = (id: string, name: string) => kn(c, pre + id, name);
    const dyn = b >= 4;
    return {
      ...common(c),
      toggles: [tg(c, pre + 'on', 'ON', NB_NAMES[b] + L(' on', ' encendida')), tg(c, pre + 'solo', 'SOLO', `${NB_NAMES[b]} solo`)],
      bandTitle: L('BAND', 'BANDA') + ' · ' + NB_NAMES[b],
      bandBig: dyn ? [n('freq', 'FREQ'), n('thresh', 'THRESH')] : [n('thresh', 'THRESH'), n('range', 'RANGE')],
      bandSmall: dyn ? [n('range', 'RANGE'), n('q', 'Q'), n('attack', 'ATTACK'), n('release', 'RELEASE')]
        : [n('attack', 'ATTACK'), n('release', 'RELEASE'), n('gain', 'GAIN'), kn(c, 'knee', 'KNEE')],
      globalTitle: 'GLOBAL',
      globalKnobs: [kn(c, 'ratio', 'RATIO'), dyn ? n('gain', 'GAIN') : kn(c, `xover${Math.min(3, b + 1)}`, 'X-OVER'), kn(c, 'output', 'OUTPUT'), kn(c, 'mix', 'MIX')]
    };
  }
};

const pulsar: RackView = {
  key: 'pulsar', html: tPulsar, u: 3, screen: 'pulsar',
  render(c) {
    const b = c.local.band ?? 0;
    const pre = `e${b + 1}_`;
    const n = (id: string, name: string) => kn(c, pre + id, name);
    const types = param(c, pre + 'type').options;
    return {
      ...common(c),
      toggles: [tg(c, pre + 'on', 'ON', L(`Band ${b + 1} on`, `Banda ${b + 1} encendida`))],
      bandTitle: `${L('BAND', 'BANDA')} ${b + 1} · ${types[idx(c, pre + 'type')]}`,
      bandBig: [n('freq', 'FREQ'), n('gain', 'GAIN')],
      bandSmall: [n('q', 'Q'), n('thresh', 'THRESH'), n('range', 'RANGE'), kn(c, 'output', 'OUTPUT')],
      globalTitle: '', globalKnobs: []
    };
  }
};

// ---------------------------------------------------------------------------
// Ember EM-2 (disposicion de Corona) y Comet CM-1 (disposicion de Dusk)
const ember: RackView = {
  key: 'ember', html: tEmber, u: 2,
  render(c) {
    return {
      ...common(c), __sel_meter: selv(c, 'meter'), __sel_type: selv(c, 'type'),
      ...stereoLevel(c, idx(c, 'meter') === 0 ? 'in' : 'out'),
      typeDeg: selv(c, 'type').deg,
      bigKnobs: ['drive', 'tone', 'output', 'mix'].map((id) => kn(c, id)),
      smallKnobs: ['bump', 'hf', 'wow', 'flutter'].map((id) => kn(c, id)),
      toggles: [tg(c, 'auto', 'AUTO'), tg(c, 'emph'), tg(c, 'hiss')]
    };
  }
};
// Parallax PX-4 (disposicion de Horizon) y Orbit OB-2 (disposicion de Corona)
const parallax: RackView = {
  key: 'parallax', html: tParallax, u: 2,
  render(c) {
    const corrMode = idx(c, 'meter') === 1;
    const lv = stereoLevel(c, 'out');
    const corr = Math.max(-1, Math.min(1, c.m.extra[0] ?? 0));
    const band = (name: string, w: string, x: string, solo: string, aria: string) =>
      ({ name, gain: kn(c, w), freq: kn(c, x), sw: sw2(c, solo, aria, 'SOLO', '') });
    return {
      ...common(c), __sel_meter: selv(c, 'meter'), __eq_in: tg(c, 'side', 'SIDE', 'Side listen'),
      ...lv,
      // CORR: -1 (fase invertida) en el tope izquierdo, 0 al centro, +1 (mono) en el tope derecho
      ...(corrMode ? { needleT: `rotate(${(c.m.active ? corr * 48 : -48).toFixed(2)} 150 200)`, grText: c.m.active ? (corr >= 0 ? '+' : '') + corr.toFixed(2) : '' } : {}),
      // columna izquierda: MONO BASS y SPACE; la perilla chica de HIGH es BALANCE (impresa L … R)
      filters: [kn(c, 'mono_bass', 'MONO'), kn(c, 'space', 'SPACE')],
      bands: [
        band('LOW', 'width_lo', 'x1', 'solo_lo', 'Low band solo'),
        band('LO-MID', 'width_lm', 'x2', 'solo_lm', 'Low-mid band solo'),
        band('HI-MID', 'width_hm', 'x3', 'solo_hm', 'High-mid band solo'),
        band('HIGH', 'width_hi', 'balance', 'solo_hi', 'High band solo')
      ],
      outKnob: kn(c, 'output')
    };
  }
};
const SYNC_LABELS = ['2/1', '1/2', '1/8', '1/16', '1/32'];   // zonas de RATE en 0, .25, .5, .75 y 1
const orbit: RackView = {
  key: 'orbit', html: tOrbit, u: 2,
  render(c) {
    const rate = kn(c, 'rate');
    if (on(c, 'sync')) [rate.l0, rate.l1, rate.l2, rate.l3, rate.l4] = SYNC_LABELS;
    return {
      ...common(c), __sel_meter: selv(c, 'meter'), __sel_type: selv(c, 'type'),
      ...stereoLevel(c, idx(c, 'meter') === 0 ? 'in' : 'out'),
      typeDeg: selv(c, 'type').deg,
      bigKnobs: [rate, kn(c, 'depth'), kn(c, 'feedback'), kn(c, 'mix')],
      smallKnobs: ['manual', 'spread', 'shape', 'output'].map((id) => kn(c, id)),
      toggles: [tg(c, 'sync'), tg(c, 'stages', '8 STG'), tg(c, 'harm', 'HARM'), tg(c, 'wet')]
    };
  }
};
// Nova (Zenith), Gemini (Halo), Vulcan (Aurora), Umbra (Twilight), Nimbus (Solstice)
const nova: RackView = {
  key: 'nova', html: tNova, u: 1,
  render(c) {
    const m = c.m, level = mx(m.ledOut);   // medidor de Zenith: la aguja y los LED muestran cuanto se recorta
    const leds = Array.from({ length: 24 }, (_, i) => {
      const db = -24 + i + 1;
      if (db > level + 0.5) return offL;
      if (db > -3) return lampL('#C9412F');
      if (db > -12) return lampL('#DE9A3A');
      return lampL('#D9C27A');
    });
    return {
      ...common(c),
      needleT: `rotate(${needle(-m.grVu, TAB1U).toFixed(2)} 150 205)`,
      grText: fmtGr(m.grText, m.active), grSegs: grBar(m.grLed), leds,
      knobs: ['input', 'ceiling', 'soft'].map((id) => kn(c, id)),
      toggles: ['overs', 'link', 'match', 'delta'].map((id) => tg(c, id))
    };
  }
};
const gemini: RackView = {
  key: 'gemini', html: tGemini, u: 1,
  render(c) {
    return {
      ...common(c), ...monoOut(c),
      knobs: ['detune', 'delay', 'width', 'mix'].map((id) => kn(c, id)),
      toggles: [tg(c, 'voices4', '4 VOX'), tg(c, 'hpf'), tg(c, 'human'), tg(c, 'wet')]
    };
  }
};
const vulcan: RackView = {
  key: 'vulcan', html: tVulcan, u: 1,
  render(c) {
    const s = selv(c, 'type', [-62, -22, 22, 62]);
    return {
      ...common(c), ...monoOut(c), __sel_type: s, typeDeg: s.deg,
      knobs: ['drive', 'tone', 'level', 'bias', 'mix'].map((id) => kn(c, id)),
      toggles: ['tight', 'mid', 'bright', 'gate'].map((id) => tg(c, id))
    };
  }
};
const umbra: RackView = {
  key: 'umbra', html: tUmbra, u: 1,
  render(c) {
    return {
      ...common(c), ...monoOut(c), __sel_range: selv(c, 'range'), divDeg: selv(c, 'range').deg,
      knobs: ['dry', 'sub1', 'sub2', 'up', 'tone'].map((id) => kn(c, id)),
      toggles: [tg(c, 'gate'), tg(c, 'square')]
    };
  }
};
const nimbus: RackView = {
  key: 'nimbus', html: tNimbus, u: 2,
  render(c) {
    const m = c.m, mode = idx(c, 'meter');   // medidor de Solstice: GR (cuanto se quita) / IN / OUT
    const v = mode === 0 ? -m.grVu : mode === 1 ? mx(m.vuIn) : mx(m.vuOut);
    return {
      ...common(c), __sel_meter: selv(c, 'meter'),
      needleT: `rotate(${needle(Math.min(3, v), TAB2U).toFixed(2)} 150 200)`,
      grText: fmtGr(m.grText, m.active), grSegs: grBar(m.grLed), outSegs: bar(mx(m.ledOut), mx(m.holdOut)),
      knobs: ['reduction', 'sens', 'smooth', 'hum', 'harmonics', 'output'].map((id) => kn(c, id)),
      toggles: [tg(c, 'freeze'), tg(c, 'hz60'), tg(c, 'delta'), tg(c, 'lowcut')]
    };
  }
};
// Lyra LY-3 (3U con pantalla: grafico de afinacion y teclado de notas)
const lyra: RackView = {
  key: 'lyra', html: tLyra, u: 3, screen: 'lyra',
  render(c) {
    return {
      ...common(c),
      toggles: [],
      corrTitle: L('CORRECTION', 'CORRECCIÓN'),
      corrBig: [kn(c, 'speed'), kn(c, 'amount')],
      corrSmall: [kn(c, 'humanize'), kn(c, 'flex'), kn(c, 'transpose'), kn(c, 'ref')],
      outTitle: L('OUTPUT', 'SALIDA'),
      outKnobs: [kn(c, 'mix'), kn(c, 'output')]
    };
  }
};
// Vega VG-2 y Quasar QR-2 (disposicion de Orbit / Corona), Sirius SR-1 (disposicion de Twilight)
const vega: RackView = {
  key: 'vega', html: tVega, u: 2,
  render(c) {
    return {
      ...common(c), __sel_meter: selv(c, 'meter'), __sel_mode: selv(c, 'mode'),
      ...stereoLevel(c, idx(c, 'meter') === 0 ? 'in' : 'out'),
      typeDeg: selv(c, 'mode').deg,
      bigKnobs: ['pitch', 'formant', 'mix', 'output'].map((id) => kn(c, id)),
      smallKnobs: ['fine', 'voice2', 'level2', 'glide'].map((id) => kn(c, id)),
      toggles: [tg(c, 'keep', 'KEEP FMT', 'Keep formant'), tg(c, 'hq'), tg(c, 'wide')]
    };
  }
};
const fmtHz = (hz: number) => (hz >= 1000 ? (hz / 1000).toFixed(hz >= 10000 ? 0 : 1) + 'k' : Math.round(hz).toString());
const quasar: RackView = {
  key: 'quasar', html: tQuasar, u: 2,
  render(c) {
    const pedalMode = idx(c, 'mode') === 2;
    const fr = kn(c, 'freq', pedalMode ? 'PEDAL' : 'FREQ');
    if (pedalMode) [fr.l0, fr.l1, fr.l2, fr.l3, fr.l4] = ['HEEL', '', '', '', 'TOE'];
    const rate = kn(c, 'rate');
    if (on(c, 'sync')) [rate.l0, rate.l1, rate.l2, rate.l3, rate.l4] = SYNC_LABELS;
    const showFreq = idx(c, 'meter') === 0;
    const lv = stereoLevel(c, 'out');
    // FREQ: la aguja recorre 100 Hz (tope izquierdo) … 6.4 kHz (tope derecho)
    const hz = c.m.extra[0] ?? 400;
    const t = Math.max(0, Math.min(1, Math.log2(Math.max(1, hz) / 100) / 6));
    return {
      ...common(c), __sel_meter: selv(c, 'meter'), __sel_mode: selv(c, 'mode'),
      ...lv,
      ...(showFreq ? { needleT: `rotate(${(c.m.active ? -48 + 96 * t : -48).toFixed(2)} 150 200)`, grText: c.m.active ? fmtHz(hz) : '' } : {}),
      typeDeg: selv(c, 'mode').deg,
      bigKnobs: [fr, kn(c, 'range'), kn(c, 'reso'), kn(c, 'mix')],
      smallKnobs: [kn(c, 'sens'), kn(c, 'speed'), rate, kn(c, 'output')],
      toggles: [tg(c, 'sync'), tg(c, 'lp', 'LP', 'Low pass'), tg(c, 'stereo')]
    };
  }
};
const sirius: RackView = {
  key: 'sirius', html: tSirius, u: 1,
  render(c) {
    return {
      ...common(c), ...monoOut(c), __sel_mode: selv(c, 'mode'), divDeg: selv(c, 'mode').deg,
      knobs: ['tune', 'drive', 'amount', 'bass', 'output'].map((id) => kn(c, id)),
      toggles: [tg(c, 'listen'), tg(c, 'low'), tg(c, 'air')]
    };
  }
};
const comet: RackView = {
  key: 'comet', html: tComet, u: 1,
  render(c) {
    // aguja y LED: cuanto cambia (sin signo); la lectura numerica lleva el signo (+ realza, - atenua)
    const d = c.m.extra[0] ?? 0;
    return {
      ...common(c), ...grMeter1U(c), __sel_speed: selv(c, 'speed'), modeDeg: selv(c, 'speed').deg,
      grText: !c.m.active || Math.abs(d) < 0.05 ? '' : (d > 0 ? '+' : '') + d.toFixed(1),
      knobs: ['attack', 'sustain', 'mix', 'output'].map((id) => kn(c, id)),
      toggles: ['clip', 'diff', 'link'].map((id) => tg(c, id))
    };
  }
};

export const VIEWS: Record<string, RackView> = Object.fromEntries(
  [solstice, zenith, horizon, corona, twilight, eclipse, flare, meridian, aurora, halo, lumen, dusk, prism, equinox, nebula, pulsar, ember, comet, parallax, orbit, nova, gemini, vulcan, umbra, nimbus, lyra, vega, quasar, sirius].map((v) => [v.key, v])
);
export { specFor, isOffAt };
