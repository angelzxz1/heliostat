// Respuesta en frecuencia de los filtros de Pulsar / Nebula para dibujarla en las pantallas.
// Misma matematica que source/core/Svf.h (SVF trapezoidal = prototipo analogico con prewarp):
//   H(s) = (m0·D + m1·s + m2) / D,  D = s² + k·s + 1,  s = j·tan(πf/fs) / g
export const TYPES = ['BELL', 'LOW SHELF', 'HIGH SHELF', 'LOW CUT', 'HIGH CUT', 'NOTCH', 'BAND PASS', 'TILT'];
export const T = { bell: 0, lowShelf: 1, highShelf: 2, lowCut: 3, highCut: 4, notch: 5, bandPass: 6, tilt: 7 } as const;
export const hasGain = (t: number) => t === T.bell || t === T.lowShelf || t === T.highShelf || t === T.tilt;

type Shape = 'bell' | 'lowShelf' | 'highShelf' | 'tilt' | 'lowpass' | 'highpass' | 'notch' | 'bandpass';
interface Sec { g: number; k: number; m0: number; m1: number; m2: number; out: number }

function sec(shape: Shape, fs: number, fIn: number, qIn: number, gainDb: number): Sec {
  const f = Math.max(5, Math.min(fs * 0.49, fIn)), q = Math.max(0.025, qIn);
  const A = Math.pow(10, gainDb / 40);
  let g = Math.tan((Math.PI * f) / fs), k = 1 / q, m0 = 1, m1 = 0, m2 = 0, out = 1;
  switch (shape) {
    case 'bell': k = 1 / (q * A); m1 = k * (A * A - 1); break;
    case 'lowShelf': g /= Math.sqrt(A); m1 = k * (A - 1); m2 = A * A - 1; break;
    case 'highShelf': g *= Math.sqrt(A); m0 = A * A; m1 = k * (1 - A) * A; m2 = 1 - A * A; break;
    case 'tilt': g *= Math.sqrt(A); m0 = A * A; m1 = k * (1 - A) * A; m2 = 1 - A * A; out = 1 / A; break;
    case 'lowpass': m0 = 0; m1 = 0; m2 = 1; break;
    case 'highpass': m0 = 1; m1 = -k; m2 = -1; break;
    case 'notch': m0 = 1; m1 = -k; m2 = 0; break;
    case 'bandpass': m0 = 0; m1 = k; m2 = 0; break;
  }
  return { g, k, m0, m1, m2, out };
}

function magSec(s: Sec, fs: number, f: number): number {
  const W = Math.tan((Math.PI * Math.min(f, fs * 0.4999)) / fs) / s.g;
  const dRe = 1 - W * W, dIm = s.k * W;
  const nRe = s.m0 * dRe + s.m2, nIm = s.m0 * dIm + s.m1 * W;
  return (Math.sqrt(nRe * nRe + nIm * nIm) / Math.sqrt(dRe * dRe + dIm * dIm)) * s.out;
}

const butterQ = (order: number, i: number) => 1 / (2 * Math.cos(((2 * i + 1) * Math.PI) / (2 * order)));

export interface BandCfg { type: number; freq: number; gain: number; q: number; slope: number }

/** Magnitud (lineal) de una banda de Pulsar en f. */
export function bandMag(b: BandCfg, fs: number, f: number): number {
  switch (b.type) {
    case T.bell: return magSec(sec('bell', fs, b.freq, b.q, b.gain), fs, f);
    case T.lowShelf: return magSec(sec('lowShelf', fs, b.freq, b.q * 0.7071, b.gain), fs, f);
    case T.highShelf: return magSec(sec('highShelf', fs, b.freq, b.q * 0.7071, b.gain), fs, f);
    case T.tilt: return magSec(sec('tilt', fs, b.freq, b.q * 0.5, b.gain), fs, f);
    case T.notch: return magSec(sec('notch', fs, b.freq, b.q, 0), fs, f);
    case T.bandPass: return magSec(sec('bandpass', fs, b.freq, b.q, 0), fs, f);
    default: {
      const hp = b.type === T.lowCut;
      if (b.slope <= 0) {
        const W = Math.tan((Math.PI * Math.min(f, fs * 0.4999)) / fs) / Math.tan((Math.PI * Math.min(b.freq, fs * 0.49)) / fs);
        return hp ? W / Math.sqrt(1 + W * W) : 1 / Math.sqrt(1 + W * W);
      }
      const order = 2 << (b.slope - 1), n = Math.min(8, order / 2);
      let m = 1;
      for (let i = 0; i < n; i++) {
        let q = butterQ(order, i);
        if (i === n - 1) q *= b.q;
        m *= magSec(sec(hp ? 'highpass' : 'lowpass', fs, b.freq, q, 0), fs, f);
      }
      return m;
    }
  }
}

/** Campana simple (bandas dinamicas de Nebula). */
export function bellMag(fs: number, freq: number, q: number, gainDb: number, f: number): number {
  return magSec(sec('bell', fs, freq, q, gainDb), fs, f);
}

// --- ejes de las pantallas -------------------------------------------------------------------------
export const F_MIN = 20, F_MAX = 20000;
export const xOfF = (f: number, w: number) => (Math.log(f / F_MIN) / Math.log(F_MAX / F_MIN)) * w;
export const fOfX = (x: number, w: number) => F_MIN * Math.pow(F_MAX / F_MIN, Math.max(0, Math.min(1, x / w)));
export const toDb = (m: number) => 20 * Math.log10(Math.max(1e-9, m));
export function freqText(f: number): string { return f >= 1000 ? (f / 1000).toFixed(f >= 10000 ? 1 : 2) + ' kHz' : f.toFixed(f < 100 ? 1 : 0) + ' Hz'; }
/** Puntos logaritmicos de 20 Hz a 20 kHz para trazar curvas. */
export const CURVE_F = Array.from({ length: 320 }, (_, i) => F_MIN * Math.pow(F_MAX / F_MIN, i / 319));
/** Centros de las 96 bandas del analizador (Analyzer.h). */
export const SPEC_F = Array.from({ length: 96 }, (_, i) => 20 * Math.pow(1000, (i + 0.5) / 96));
