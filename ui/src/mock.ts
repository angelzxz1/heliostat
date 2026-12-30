// Backend simulado para desarrollar la interfaz en un navegador (sin el plugin).
// Reproduce las reglas de la cadena (INSTRUCCIONES.md §4) y genera medidores de prueba.
import type { Backend, HostState, SlotInfo } from './bridge';
import { RACKS, ROUTING, specFor, toValue, toPosition, positionForIndex, ParamSpec } from './spec';
import rackPresets from '../../shared/rackpresets.json';

type Seg = 'pre' | 'a' | 'b' | 'post';

export function createMockBackend(): Backend {
  const listeners: Record<string, ((p: any) => void)[]> = {};
  const emit = (ev: string, p: any) => (listeners[ev] ?? []).forEach((f) => f(p));
  const pv: Record<string, number[]> = {};
  const bypass = new Array(16).fill(0);
  const segs: Record<Seg, SlotInfo[]> = { pre: [], a: [], b: [], post: [] };
  let split = false, sel: { seg: string; i: number } | undefined, nextId = 1, scale = 1;
  let preset = { name: 'CRUNCH LEAD · DOBLE CAMINO', dirty: false };
  const io = { in: 'STEREO', out: 'STEREO', busIn: 2, busOut: 2 };

  const total = () => segs.pre.length + segs.a.length + segs.b.length + segs.post.length;
  const freePool = () => { const used = new Set(Object.values(segs).flat().map((s) => s.pool)); for (let i = 0; i < 16; i++) if (!used.has(i)) return i; return -1; };
  const defaults = (pool: number, type: string) => { pv['p' + pool] = specFor(type).params.map((p) => p.def); bypass[pool] = 0; };
  const insertAt = (type: string, s: Seg, i: number) => {
    if (total() >= 16 || ((s === 'a' || s === 'b') && segs[s].length >= 8)) return;
    const pool = freePool();
    const slot: SlotInfo = { id: 's' + nextId++, type, pool, amp: { label: '', file: '', detail: '' }, ir: { label: '', file: '', detail: '' } };
    defaults(pool, type);
    segs[s].splice(Math.max(0, Math.min(segs[s].length, i)), 0, slot);
    sel = { seg: s, i: segs[s].indexOf(slot) };
  };
  const validate = () => {
    if (sel && (sel.seg === 'split' || sel.seg === 'mix')) { if (!split) sel = { seg: 'pre', i: 0 }; else return; }
    const ok = (x: { seg: string; i: number }) => !(x.seg === 'b' && !split) && !!(segs as any)[x.seg]?.[x.i];
    if (sel && ok(sel)) return;
    sel = undefined;
    for (const s of ['pre', 'a', 'b', 'post'] as Seg[]) if ((s !== 'b' || split) && segs[s].length) { sel = { seg: s, i: 0 }; return; }
  };
  const locate = (id: string): [Seg, number] | null => { for (const s of ['pre', 'a', 'b', 'post'] as Seg[]) { const i = segs[s].findIndex((x) => x.id === id); if (i >= 0) return [s, i]; } return null; };
  const state = (): HostState => ({
    split, count: segs.pre.length + segs.a.length + segs.post.length + (split ? segs.b.length : 0), total: total(), atLimit: total() >= 16, maxPerPath: 8,
    segs: JSON.parse(JSON.stringify(segs)), sel, preset, scale, latency: 0,
    canUndo: undo.length > 0 || editTimer !== undefined, canRedo: redo.length > 0, io: { ...io }
  });

  // historial: instantaneas completas (como el host real)
  const undo: string[] = [], redo: string[] = [];
  let editTimer: number | undefined;
  const snap = () => JSON.stringify({ segs, split, sel, pv, bypass, preset, io });
  let current = '';
  const commit = () => { const s = snap(); if (s === current) return; if (current) undo.push(current); current = s; redo.length = 0; };
  const restore = (s: string) => {
    const o = JSON.parse(s);
    (Object.keys(segs) as Seg[]).forEach((k) => (segs[k] = o.segs[k]));
    split = o.split; sel = o.sel; Object.assign(io, o.io); Object.assign(pv, o.pv); o.bypass.forEach((v: number, i: number) => (bypass[i] = v));
    current = s; preset = { ...o.preset, dirty: true };
    const all: Record<string, number> = {};
    for (const k of Object.keys(pv)) pv[k].forEach((v, i) => (all[(/^p\d+$/.test(k) ? k.slice(1) : k) + ':' + i] = v));
    bypass.forEach((v, i) => (all['b:' + i] = v));
    emit('rsParams', all);
  };

  // preset del diseno
  const load = () => {
    (Object.keys(segs) as Seg[]).forEach((k) => (segs[k] = []));
    nextId = 1;
    const c: Record<Seg, string[]> = { pre: ['eclipse', 'flare'], a: ['twilight', 'corona'], b: ['aurora', 'horizon'], post: ['solstice', 'zenith'] };
    (Object.keys(c) as Seg[]).forEach((s) => c[s].forEach((t) => insertAt(t, s, 99)));
    split = true; sel = { seg: 'pre', i: 1 };
    pv.prism = ROUTING.prism.params.map((p) => p.def);
    pv.equinox = ROUTING.equinox.params.map((p) => p.def);
    const eq = ROUTING.equinox.params.map((p) => p.id);
    const setEq = (id: string, v: number) => (pv.equinox[eq.indexOf(id)] = v);
    setEq('balance', 0.4); setEq('level_a', 0.8); setEq('level_b', 0.75); setEq('pan_a', 0.35); setEq('pan_b', 0.65); setEq('align_b', 0.1); setEq('phase_b', 1);
  };
  load();
  setTimeout(() => (current = snap()));
  // ?rack=clave selecciona (o inserta) un equipo; ?digital=1 pone los medidores en LED (solo para pruebas visuales)
  const q = new URLSearchParams(location.search);
  const want = q.get('rack');
  const unit = q.get('unit');   // plugin suelto: un unico equipo
  if (unit) { (Object.keys(segs) as Seg[]).forEach((s) => (segs[s] = [])); split = false; insertAt(unit, 'pre', 0); }
  if (want === 'prism') sel = { seg: 'split', i: 0 };
  else if (want === 'equinox') sel = { seg: 'mix', i: 0 };
  else if (want) {
    const l = (['pre', 'a', 'b', 'post'] as Seg[]).map((g) => [g, segs[g].findIndex((x) => x.type === want)] as const).find(([, i]) => i >= 0);
    if (l) sel = { seg: l[0], i: l[1] }; else insertAt(want, 'post', 99);
    const rp = q.get('rp');   // ?rp=NOMBRE: preset de equipo (pruebas visuales)
    if (rp) setTimeout(() => { const sl = Object.values(segs).flat().find((x) => x.type === want); if (sl) emit('rsState', handlers.rsRackPreset('load', sl.id, rp)); });
  }
  if (q.get('carts')) {   // ?carts=1: nombres largos y un error, para revisar el recorte del texto
    const fl = Object.values(segs).flat().find((x) => x.type === 'flare');
    if (fl) {
      fl.amp = { label: 'MARSHALL JCM800 2203 CRUNCH HIGH GAIN CAPTURE', file: 'Marshall_JCM800_2203_crunch_high_gain_capture_v2_final.nam', detail: 'standard' };
      fl.ir = { label: 'BROKEN IMPULSE', file: 'broken_impulse_response.wav', detail: 'ERROR: archivo de IR invalido' };
    }
  }
  if (q.get('digital')) {
    for (const k of Object.keys(pv)) {
      const type = k === 'prism' || k === 'equinox' ? k : Object.values(segs).flat().find((x) => 'p' + x.pool === k)?.type;
      if (!type) continue;
      const i = specFor(type).params.findIndex((p) => p.id === 'meter_mode');
      if (i >= 0) pv[k][i] = 1;
    }
  }

  const allParams = () => {
    const o: any = { prism: pv.prism, equinox: pv.equinox };
    for (let p = 0; p < 16; p++) { o['p' + p] = pv['p' + p] ?? []; o['b' + p] = bypass[p]; }
    return o;
  };

  const handlers: Record<string, (...a: any[]) => any> = {
    rsReady: () => ({ state: state(), params: allParams() }),
    rsParam: (t: any, i: number, v: number) => {
      const k = typeof t === 'number' ? 'p' + t : t;
      if (t === 'bypass') bypass[i] = v; else (pv[k] ??= [])[i] = v;
      preset.dirty = true;
      if (typeof t === 'number') { const sl = Object.values(segs).flat().find((x) => x.pool === t); if (sl?.preset) sl.presetDirty = true; }
      const first = editTimer === undefined;
      window.clearTimeout(editTimer);
      editTimer = window.setTimeout(() => { editTimer = undefined; commit(); emit('rsState', state()); }, 350);
      if (first) setTimeout(() => emit('rsState', state()));
    },
    rsHistory: (op: string) => {
      if (editTimer !== undefined) { window.clearTimeout(editTimer); editTimer = undefined; commit(); }
      const from = op === 'redo' ? redo : undo, to = op === 'redo' ? undo : redo;
      const s = from.pop();
      if (s) { to.push(current); restore(s); }
      return state();
    },
    rsRackPreset: (op: string, id: string, name?: string) => {
      const l = locate(id); if (!l) return op === 'list' ? [] : state();
      const slot = segs[l[0]][l[1]], spec = specFor(slot.type);
      const user: Record<string, Record<string, number | string>> = ((window as any).__rsUserRack ??= {});
      const factory = ((rackPresets as any)[slot.type] ?? []) as { name: string; params: Record<string, number> }[];
      if (op === 'list') return [...factory.map((p) => ({ name: p.name, factory: true })), ...Object.keys(user).filter((k) => k.startsWith(slot.type + '/')).map((k) => ({ name: k.split('/')[1], factory: false }))];
      if (op === 'load') {
        const prm = factory.find((p) => p.name === name)?.params ?? user[slot.type + '/' + name];
        if (prm) {
          const dec = (p: ParamSpec, v: any) => typeof v === 'string' ? positionForIndex(p, Math.max(0, p.options.findIndex((o) => o.toUpperCase() === v.toUpperCase()))) : typeof v === 'boolean' ? (v ? 1 : 0) : toPosition(p, v);
          pv['p' + slot.pool] = spec.params.map((p) => (p.id in prm ? dec(p, (prm as any)[p.id]) : p.def));
          emit('rsParams', Object.fromEntries(pv['p' + slot.pool].map((v, i) => [`${slot.pool}:${i}`, v])));
          slot.preset = name; slot.presetDirty = false; commit();
        }
      } else if (op === 'save' && name) {
        user[slot.type + '/' + name.toUpperCase()] = Object.fromEntries(spec.params.map((p, i) => { const v = toValue(p, pv['p' + slot.pool][i]); return [p.id, p.kind === 'sel' ? p.options[v] : v]; }));
        slot.preset = name.toUpperCase(); slot.presetDirty = false;
      } else if (op === 'delete') { delete user[slot.type + '/' + name]; if (slot.preset === name) slot.preset = ''; }
      return state();
    },
    rsGesture: () => undefined,
    rsChain: (op: string, ...a: any[]) => {
      if (op === 'insert') {
        if (a[1]) insertAt(a[0], a[1], a[2]);
        else {
          validate();
          let s: Seg = 'post', i = segs.post.length;
          if (sel?.seg === 'mix') { s = 'post'; i = 0; } else if (sel?.seg === 'split') { s = 'a'; i = 0; } else if (sel) { s = sel.seg as Seg; i = sel.i + 1; }
          insertAt(a[0], s, i);
        }
      } else if (op === 'remove') {
        const l = locate(a[0]);
        if (l) { segs[l[0]].splice(l[1], 1); if (sel && sel.seg === l[0]) sel = { seg: l[0], i: Math.max(0, sel.i >= l[1] ? sel.i - 1 : sel.i) }; }
      } else if (op === 'move') {
        const l = locate(a[0]);
        if (l) {
          const [slot] = segs[l[0]].splice(l[1], 1);
          let i = a[2]; if (l[0] === a[1] && i > l[1]) i--;
          segs[a[1] as Seg].splice(Math.max(0, Math.min(segs[a[1] as Seg].length, i)), 0, slot);
          sel = { seg: a[1], i: segs[a[1] as Seg].indexOf(slot) };
        }
      } else if (op === 'duplicate') {
        const l = locate(a[0]);
        if (l) { const src = segs[l[0]][l[1]]; insertAt(src.type, l[0], l[1] + 1); const d = segs[l[0]][l[1] + 1]; if (d) pv['p' + d.pool] = [...(pv['p' + src.pool] ?? [])]; }
      } else if (op === 'split') split = !!a[0];
      else if (op === 'io') (io as any)[a[0]] = a[1];
      else if (op === 'select') sel = { seg: a[0], i: a[1] };
      else if (op === 'bypass') { const l = locate(a[0]); if (l) { const p = segs[l[0]][l[1]].pool; bypass[p] = bypass[p] >= 0.5 ? 0 : 1; emit('rsParams', { ['b:' + p]: bypass[p] }); } }
      else if (op === 'reset') { const l = locate(a[0]); if (l) { const s = segs[l[0]][l[1]]; defaults(s.pool, s.type); emit('rsParams', Object.fromEntries(pv['p' + s.pool].map((v, i) => [`${s.pool}:${i}`, v]))); } }
      validate();
      if (op !== 'select') { preset.dirty = true; commit(); }
      return state();
    },
    rsPreset: (op: string, ...a: any[]) => {
      if (op === 'list') return ['CRUNCH LEAD · DOBLE CAMINO', 'MIX BUS', 'VOZ', 'MASTER', 'LIMPIO A/B'].map((name) => ({ name, factory: true }));
      if (op === 'load' || op === 'next' || op === 'prev') { load(); preset = { name: a[0] ?? preset.name, dirty: false }; emit('rsParams', {}); setTimeout(() => emit('rsReadyAgain', 0)); }
      if (op === 'saveAs' || op === 'rename') preset = { name: String(a[0]).toUpperCase(), dirty: false };
      if (op === 'save') preset.dirty = false;
      if (op === 'delete') return state();
      if (op === 'init') { (Object.keys(segs) as Seg[]).forEach((k) => (segs[k] = [])); split = false; sel = undefined; preset = { name: 'INIT', dirty: false }; }
      if (op !== 'list') commit();
      return state();
    },
    rsFlare: (op: string, id: string, kind: 'amp' | 'ir', name?: string) => {
      const l = locate(id); if (!l) return state();
      const s = segs[l[0]][l[1]];
      if (op === 'browse' || op === 'data') {
        const file = name ?? (kind === 'amp' ? 'plexi_crunch.nam' : '4x12_greenback_sm57.wav');
        s[kind] = { label: file.replace(/\.[^.]+$/, '').replace(/_/g, ' ').toUpperCase(), file, detail: kind === 'amp' ? 'standard' : '200 ms' };
      } else if (op === 'rename') s[kind]!.label = String(name).toUpperCase();
      return state();
    },
    rsUi: (what: string, v: number) => { if (what === 'scale') scale = v; }
  };

  // medidores de prueba: valores de demostracion del prototipo con algo de movimiento
  let t = 0;
  setInterval(() => {
    t += 1 / 30;
    const wob = (a: number) => a + 1.2 * Math.sin(t * 1.7) + 0.6 * Math.sin(t * 5.3);
    const s = sel && (sel.seg === 'split' ? 'prism' : sel.seg === 'mix' ? 'equinox' : (segs as any)[sel.seg]?.[sel.i]?.id);
    const type = s === 'prism' || s === 'equinox' ? s : sel ? (segs as any)[sel.seg]?.[sel.i]?.type : '';
    const pool = sel && s !== 'prism' && s !== 'equinox' ? (segs as any)[sel.seg]?.[sel.i]?.pool : -1;
    const powerIdx = type ? specFor(type).params.findIndex((p) => p.id === 'power') : -1;
    const powered = pool >= 0 ? (pv['p' + pool]?.[powerIdx] ?? 1) >= 0.5 && bypass[pool] < 0.5 : true;
    const demoGr: Record<string, number> = { solstice: 6, zenith: 4.5, eclipse: 12, dusk: 5, comet: 3, nova: 2, nimbus: 8 };
    const rms = wob(-22), pk = rms + 9;
    const lumenTarget = type === 'lumen' ? [-23, -16, -14][Math.round((pv['p' + pool]?.[0] ?? 1) * 2)] : -14;
    emit('rsMeters', {
      cpu: 9, ga: 1.15, gb: 0.85,
      m: s ? {
        target: s, active: powered, inPeak: [pk, pk - 1], inRms: [rms, rms - 1], outPeak: [pk + 1, pk], outRms: [rms + 1, rms],
        gr: Math.max(0, wob(demoGr[type] ?? 0)),
        extra: type === 'meridian' ? [3 + 2 * Math.sin(t), 4, 1, 82.4, 440, 0, 0, 0]
          : type === 'lumen' ? [lumenTarget + wob(0.5), lumenTarget - 1 + 0.3 * Math.sin(t), -14.2, 6.4, -1.1, 0.6, lumenTarget, 0]
          : type === 'zenith' ? [-1.5, 0, 0, 0, 0, 0, 0, 0]
          : type === 'comet' ? [4 * Math.max(0, Math.sin(t * 4)) - 1.5, 0, 0, 0, 0, 0, 0, 0]
          : type === 'parallax' ? [0.55 + 0.3 * Math.sin(t * 0.9), 0, 0, 0, 0, 0, 0, 0]
          : type === 'orbit' ? [Math.sin(t * 2), 0, 0, 0, 0, 0, 0, 0]
          : type === 'quasar' ? [400 * Math.pow(2, 2 * Math.max(0, Math.sin(t * 3)) ** 2), 0, 0, 0, 0, 0, 0, 0]
          : type === 'lyra' ? (() => {   // una voz que canta A3, C4 y E4 con vibrato y algo desafinada
              const seq = [57, 60, 64, 60], i = Math.floor(t / 1.2) % seq.length, ph = (t % 1.2) / 1.2;
              if (ph > 0.88) return [0, 0, -1, 0, 440, 0, 0, 0];
              const sung = seq[i] + 0.35 * Math.sin(t * 0.7 + i) + 0.18 * Math.sin(t * 34) * Math.min(1, ph * 3);
              const outM = seq[i] + 0.18 * Math.sin(t * 34) * Math.min(1, ph * 3) * 0.3;
              const hz = (mm: number) => 440 * Math.pow(2, (mm - 69) / 12);
              return [hz(sung), hz(outM), seq[i], (outM - sung) * 100, 440, 0, 0, 0];
            })()
          : type === 'nebula' ? [-2.5 + Math.sin(t), -1.2 + 0.5 * Math.sin(t * 2), -3 + Math.sin(t * 1.3), -0.6, -2 + Math.sin(t * 3), 0, 0, 0]
          : type === 'pulsar' ? Array.from({ length: 8 }, (_, b) => { const sp = specFor('pulsar'); const i = sp.params.findIndex((p) => p.id === `e${b + 1}_range`); const r = toValue(sp.params[i], pv['p' + pool]?.[i] ?? 0); return r * (0.55 + 0.35 * Math.sin(t * 1.4 + b)); })
          : [0, 0, 0, 0, 0, 0, 0, 0],
        ...(type === 'nebula' || type === 'pulsar' ? { spec: fakeSpec(t, 0), specPre: fakeSpec(t, 2), fs: 48000 } : {})
      } : undefined
    });
  }, 1000 / 30);

  // espectro de prueba: ruido rosa con un bombo y una voz que se mueven
  function fakeSpec(t: number, off: number) {
    return Array.from({ length: 96 }, (_, i) => {
      const f = 20 * Math.pow(1000, (i + 0.5) / 96), o = Math.log2(f / 1000);
      const kick = 14 * Math.exp(-Math.pow(Math.log2(f / 60), 2) * 3) * (0.6 + 0.4 * Math.sin(t * 4));
      const voice = 8 * Math.exp(-Math.pow(Math.log2(f / 1800), 2) * 2);
      return -34 - 3 * o + kick + voice + off + 1.5 * Math.sin(i * 1.7 + t * 6) - (f > 14000 ? (f - 14000) / 600 : 0);
    });
  }

  void RACKS; void toValue;
  return {
    call: async (name, ...args) => handlers[name]?.(...args),
    on: (ev, fn) => { (listeners[ev] ??= []).push(fn); }
  };
}
