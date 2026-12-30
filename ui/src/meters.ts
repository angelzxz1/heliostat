// Balistica de los medidores (DISENO.md §12): VU 300 ms con ~1 % de sobreimpulso, LEDs de pico con caida
// de 20 dB/s y retencion 1.5 s, lecturas digitales a ~10 Hz (maximo del periodo para la reduccion de ganancia).
import type { MeterMsg } from './bridge';

const FLOOR = -60;

/** Aguja VU: sistema de segundo orden levemente subamortiguado (sobreimpulso ~1 %, 99 % en 300 ms). */
class Needle {
  x = FLOOR; v = 0;
  step(target: number, dt: number) {
    const zeta = 0.82, wn = 2 * Math.PI * 2.1;     // ~1 % de sobreimpulso, asentamiento ~300 ms
    const sub = Math.max(1, Math.ceil(dt / 0.004));
    const h = dt / sub;
    for (let i = 0; i < sub; i++) {
      const a = wn * wn * (target - this.x) - 2 * zeta * wn * this.v;
      this.v += a * h; this.x += this.v * h;
    }
    return this.x;
  }
}

class PeakLed {
  level = FLOOR; hold = FLOOR; holdT = 0;
  step(peak: number, dt: number) {
    this.level = peak >= this.level ? peak : Math.max(peak, this.level - 20 * dt);
    if (peak >= this.hold) { this.hold = peak; this.holdT = 1.5; }
    else if ((this.holdT -= dt) <= 0) this.hold = Math.max(this.level, this.hold - 20 * dt);
    return this.level;
  }
}

/** Lectura digital: se refresca cada 100 ms; en GR muestra el maximo del periodo. */
class Readout {
  shown = 0; acc = -Infinity; t = 0;
  step(v: number, dt: number, useMax: boolean) {
    this.acc = useMax ? Math.max(this.acc, v) : v;
    if ((this.t += dt) >= 0.1) { this.shown = this.acc; this.acc = -Infinity; this.t = 0; }
    return this.shown;
  }
}

export interface MeterView {
  active: boolean;
  vuIn: number[]; vuOut: number[];      // VU (0 = referencia)
  ledIn: number[]; ledOut: number[];    // dB (pico con caida)
  holdIn: number[]; holdOut: number[];
  grVu: number;                         // dB positivos
  grLed: number;
  grText: number;
  inText: number; outText: number;
  extra: number[];
  spec?: number[]; specPre?: number[]; fs: number;   // pantallas tactiles (Nebula, Pulsar)
}

export class MeterState {
  private nIn = [new Needle(), new Needle()]; private nOut = [new Needle(), new Needle()];
  private pIn = [new PeakLed(), new PeakLed()]; private pOut = [new PeakLed(), new PeakLed()];
  private nGr = new Needle(); private gr = 0;
  private rGr = new Readout(); private rIn = new Readout(); private rOut = new Readout();
  private last = performance.now();
  extra: number[] = [];
  spec?: number[]; specPre?: number[]; fs = 48000;
  view: MeterView = this.snapshot(false);

  constructor() { this.nGr.x = 0; }

  /** 0 VU = vuRef dBFS RMS (INSTRUCCIONES.md §10: -18 por defecto; -14/-18/-20). */
  static vuRef = -18;

  update(m: MeterMsg['m'] | undefined) {
    const now = performance.now();
    const dt = Math.min(0.2, (now - this.last) / 1000);
    this.last = now;
    const active = !!m && m.active;
    const fl = (v: number | undefined) => (active && v !== undefined && isFinite(v) ? Math.max(FLOOR, v) : FLOOR);
    for (let c = 0; c < 2; c++) {
      const ref = MeterState.vuRef;
      this.nIn[c].step(fl(m?.inRms[c]) - ref, dt);
      this.nOut[c].step(fl(m?.outRms[c]) - ref, dt);
      this.pIn[c].step(fl(m?.inPeak[c]), dt);
      this.pOut[c].step(fl(m?.outPeak[c]), dt);
    }
    const grNow = active && m ? Math.max(0, m.gr) : 0;
    // el GR cae con la balistica del detector (ya viene suavizado); la aguja anade la inercia VU
    this.gr = grNow;
    this.nGr.step(grNow, dt);
    this.rGr.step(grNow, dt, true);
    this.rIn.step(Math.max(fl(m?.inPeak[0]), fl(m?.inPeak[1])), dt, true);
    this.rOut.step(Math.max(fl(m?.outPeak[0]), fl(m?.outPeak[1])), dt, true);
    this.extra = m?.extra ?? [];
    this.spec = active ? m?.spec : undefined;
    this.specPre = active ? m?.specPre : undefined;
    if (m?.fs) this.fs = m.fs;
    this.view = this.snapshot(active);
  }

  private snapshot(active: boolean): MeterView {
    return {
      active,
      vuIn: this.nIn.map((n) => n.x), vuOut: this.nOut.map((n) => n.x),
      ledIn: this.pIn.map((p) => p.level), ledOut: this.pOut.map((p) => p.level),
      holdIn: this.pIn.map((p) => p.hold), holdOut: this.pOut.map((p) => p.hold),
      grVu: this.nGr.x, grLed: this.gr, grText: this.rGr.shown,
      inText: this.rIn.shown, outText: this.rOut.shown,
      extra: this.extra, spec: this.spec, specPre: this.specPre, fs: this.fs
    };
  }
}
