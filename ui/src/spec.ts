// Espejo en TS de source/core/Spec.cpp: misma fuente (shared/racks.json), mismas leyes de taper.
import racksJson from '../../shared/racks.json';

export type Kind = 'knob' | 'sel' | 'toggle';
export interface ParamSpec {
  id: string; name: string; kind: Kind; unit: string; law: 'lin' | 'log' | 'step' | 'purelog';
  ends: 'none' | 'offLow' | 'offHigh' | 'negInf'; scale: (number | null)[]; labels: string[]; options: string[];
  def: number; momentary: boolean; index: number;
}
export interface RackSpec {
  key: string; name: string; code: string; type: string; fn: string; u: number; group: string;
  color: string; ink: string; gf: string; gs: string; params: ParamSpec[];
}

const OFF_SPAN = 0.03;

function parseParam(p: any, index: number): ParamSpec {
  const kind: Kind = p.kind;
  const options: string[] = p.options ?? [];
  let def = 0;
  if (kind === 'toggle') def = p.def ? 1 : 0;
  else if (kind === 'sel') def = options.length > 1 ? (p.def as number) / (options.length - 1) : 0;
  else def = p.def as number;
  return {
    id: p.id, name: p.name, kind, unit: p.unit ?? '', law: p.law ?? 'lin', ends: p.ends ?? 'none',
    scale: p.scale ?? [0, 0.25, 0.5, 0.75, 1], labels: p.labels ?? [], options, def, momentary: !!p.momentary, index
  };
}

function parseRack(r: any): RackSpec {
  return { ...r, params: (r.params as any[]).map(parseParam) };
}

const data = racksJson as any;
export const RACKS: RackSpec[] = (data.racks as any[]).map(parseRack);
export const ROUTING: Record<string, RackSpec> = Object.fromEntries((data.routing as any[]).map((r) => [r.key, parseRack(r)]));
export const BY_KEY: Record<string, RackSpec> = Object.fromEntries(RACKS.map((r) => [r.key, r]));
export function specFor(key: string): RackSpec { return BY_KEY[key] ?? ROUTING[key]; }
export function paramIndex(spec: RackSpec, id: string): number { return spec.params.findIndex((p) => p.id === id); }

export function isOffAt(p: ParamSpec, pos: number): boolean {
  if (p.kind !== 'knob') return false;
  if (p.ends === 'offLow' || p.ends === 'negInf') return pos < OFF_SPAN - 1e-6;
  if (p.ends === 'offHigh') return pos > 1 - OFF_SPAN + 1e-6;
  return false;
}
export function indexAt(p: ParamSpec, pos: number): number {
  const n = Math.max(2, p.options.length);
  return Math.max(0, Math.min(n - 1, Math.round(Math.max(0, Math.min(1, pos)) * (n - 1))));
}
export function positionForIndex(p: ParamSpec, i: number): number {
  const n = Math.max(2, p.options.length);
  return Math.max(0, Math.min(n - 1, i)) / (n - 1);
}

function interp(a: number, b: number, t: number, log: boolean): number {
  if (log && a > 0 && b > 0) return a * Math.pow(b / a, t);
  return a + (b - a) * t;
}

export function toValue(p: ParamSpec, posIn: number): number {
  const pos = Math.max(0, Math.min(1, posIn));
  if (p.kind === 'toggle') return pos >= 0.5 ? 1 : 0;
  if (p.kind === 'sel') return indexAt(p, pos);
  const s = p.scale.map((v) => (v === null ? NaN : v));
  if (p.law === 'step') return s[Math.max(0, Math.min(4, Math.round(pos * 4)))];
  if (p.law === 'purelog') return s[0] * Math.pow(s[4] / s[0], pos);
  const pts = [...s]; const at = [0, 0.25, 0.5, 0.75, 1];
  if (p.ends === 'offLow') { if (pos < OFF_SPAN - 1e-6) return -Infinity; pts[0] = pts[1] * 0.5; at[0] = OFF_SPAN; }
  if (p.ends === 'negInf') { if (pos < OFF_SPAN - 1e-6) return -Infinity; pts[0] = -60; at[0] = OFF_SPAN; }
  if (p.ends === 'offHigh') { if (pos > 1 - OFF_SPAN + 1e-6) return Infinity; pts[4] = pts[3] * 2; at[4] = 1 - OFF_SPAN; }
  if (pos <= at[0]) return pts[0];
  if (pos >= at[4]) return pts[4];
  for (let i = 0; i < 4; i++) if (pos <= at[i + 1]) return interp(pts[i], pts[i + 1], (pos - at[i]) / (at[i + 1] - at[i]), p.law === 'log');
  return pts[4];
}

/** Inversa de toValue: valor real -> posicion 0..1 (lo usan las pantallas tactiles). */
export function toPosition(p: ParamSpec, v: number): number {
  if (p.kind === 'toggle') return v ? 1 : 0;
  if (p.kind === 'sel') return positionForIndex(p, Math.round(v));
  const s = p.scale.map((x) => (x === null ? NaN : x));
  if (p.law === 'step') {
    let best = 0;
    for (let i = 1; i < 5; i++) if (Math.abs(s[i] - v) < Math.abs(s[best] - v)) best = i;
    return best / 4;
  }
  if (p.law === 'purelog') return Math.max(0, Math.min(1, Math.log(v / s[0]) / Math.log(s[4] / s[0])));
  const pts = [...s]; const at = [0, 0.25, 0.5, 0.75, 1];
  if (p.ends === 'offLow') { if (v === -Infinity) return 0; pts[0] = pts[1] * 0.5; at[0] = OFF_SPAN; }
  if (p.ends === 'negInf') { if (v === -Infinity) return 0; pts[0] = -60; at[0] = OFF_SPAN; }
  if (p.ends === 'offHigh') { if (v === Infinity) return 1; pts[4] = pts[3] * 2; at[4] = 1 - OFF_SPAN; }
  if (v <= pts[0]) return at[0];
  if (v >= pts[4]) return at[4];
  const log = p.law === 'log';
  for (let i = 0; i < 4; i++) {
    const a = pts[i], b = pts[i + 1];
    if (v <= b) {
      const t = log && a > 0 && b > 0 ? Math.log(v / a) / Math.log(b / a) : (v - a) / (b - a);
      return at[i] + t * (at[i + 1] - at[i]);
    }
  }
  return at[4];
}

const fix = (v: number, d: number) => v.toFixed(d).replace(/^-(?=[0.]+$)/, '');
export function format(p: ParamSpec, pos: number): string {
  if (p.kind === 'toggle') return pos >= 0.5 ? 'ON' : 'OFF';
  if (p.kind === 'sel') return p.options[indexAt(p, pos)];
  const v = toValue(p, pos);
  if (!isFinite(v)) return p.ends === 'negInf' ? '-∞ dB' : 'OFF';
  switch (p.unit) {
    case 'pan': { const q = Math.round(v); return q === 0 ? 'C' : q < 0 ? 'L' + -q : 'R' + q; }
    case 'bal': { const a = Math.round((1 - v) * 100); return `${a} / ${100 - a}`; }
    case 'Hz': return v >= 999.5 ? fix(v / 1000, v >= 9995 ? 1 : 2) + ' kHz' : fix(v, v < 99.95 ? 1 : 0) + ' Hz';
    case 'ms': return v >= 999.5 ? fix(v / 1000, 2) + ' s' : fix(v, v < 0.995 ? 2 : v < 99.95 ? 1 : 0) + ' ms';
    case 's': return fix(v, 2) + ' s';
    case '%': return fix(v, 0) + ' %';
    case ':1': return fix(v, v < 1.95 ? 1 : 0) + ':1';
    case 'dB': case 'dBFS': return (v >= 0.05 ? '+' : '') + fix(v, 1) + ' ' + p.unit;
    default: return fix(v, 1) + (p.unit ? ' ' + p.unit : '');
  }
}
