// Valores de parametros (posicion 0..1) recibidos del procesador; las escrituras van al C++ (que avisa a la DAW).
import { backend } from './bridge';

export type Target = number | 'prism' | 'equinox';

class ParamStore {
  private v = new Map<string, number>();
  version = 0;
  bypass: number[] = new Array(16).fill(0);
  private listeners: (() => void)[] = [];

  private key(t: Target, i: number) { return `${t}:${i}`; }
  get(t: Target, i: number, def = 0): number { return this.v.get(this.key(t, i)) ?? def; }

  set(t: Target, i: number, pos: number) {
    const k = this.key(t, i);
    if (this.v.get(k) === pos) return;
    this.v.set(k, pos);
    this.version++;
    backend.call('rsParam', t, i, pos);
    this.emit();
  }
  gesture(t: Target, i: number, begin: boolean) { backend.call('rsGesture', t, i, begin); }

  /** Carga completa (rsReady): { p0: [...], b0: n, prism: [...], equinox: [...] } */
  loadAll(all: any) {
    for (let p = 0; p < 16; p++) {
      const arr = all['p' + p] as number[] | undefined;
      arr?.forEach((x, i) => this.v.set(this.key(p, i), x));
      this.bypass[p] = all['b' + p] ?? 0;
    }
    (all.prism as number[] | undefined)?.forEach((x, i) => this.v.set(this.key('prism', i), x));
    (all.equinox as number[] | undefined)?.forEach((x, i) => this.v.set(this.key('equinox', i), x));
    this.version++;
    this.emit();
  }
  /** Diferencias (rsParams): { "3:5": 0.4, "b:3": 1, "prism:0": 0.33 } */
  applyDiff(d: Record<string, number>) {
    for (const [k, x] of Object.entries(d)) {
      if (k.startsWith('b:')) this.bypass[parseInt(k.slice(2), 10)] = x;
      else this.v.set(k, x);
    }
    this.version++;
    this.emit();
  }
  onChange(fn: () => void) { this.listeners.push(fn); }
  private emit() { for (const f of this.listeners) f(); }
}

export const params = new ParamStore();
