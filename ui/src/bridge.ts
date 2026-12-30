// Puente pagina <-> C++ (juce::WebBrowserComponent). Sin JUCE (navegador) se usa el backend simulado.
import { createMockBackend } from './mock';

export type Target = number | 'prism' | 'equinox' | 'bypass';

export interface SlotInfo { id: string; type: string; pool: number; amp?: FileInfo; ir?: FileInfo; preset?: string; presetDirty?: boolean }
export interface FileInfo { label: string; file: string; detail: string }
export interface HostState {
  unit?: string; split: boolean; count: number; total: number; atLimit: boolean; maxPerPath: number;
  segs: { pre: SlotInfo[]; a: SlotInfo[]; b: SlotInfo[]; post: SlotInfo[] };
  sel?: { seg: string; i: number };
  preset: { name: string; dirty: boolean };
  scale: number; latency: number;
  canUndo?: boolean; canRedo?: boolean; vuRef?: number;
  io?: { in: string; out: string; busIn: number; busOut: number };
}
export interface MeterMsg {
  cpu: number; ga: number; gb: number;
  m?: { target: string; active: boolean; inPeak: number[]; inRms: number[]; outPeak: number[]; outRms: number[]; gr: number; extra: number[];
    spec?: number[]; specPre?: number[]; fs?: number };
}
export interface ParamValues { [k: string]: number | number[] }

export interface Backend {
  call(name: string, ...args: any[]): Promise<any>;
  on(event: 'rsState' | 'rsParams' | 'rsMeters', fn: (payload: any) => void): void;
}

declare global { interface Window { __JUCE__?: any } }

function juceBackend(): Backend {
  const juce = window.__JUCE__;
  let nextId = 0;
  const pending = new Map<number, (v: any) => void>();
  juce.backend.addEventListener('__juce__complete', ({ promiseId, result }: any) => {
    const r = pending.get(promiseId);
    if (r) { pending.delete(promiseId); r(result); }
  });
  return {
    call(name, ...args) {
      const id = nextId++;
      return new Promise((resolve) => {
        pending.set(id, resolve);
        juce.backend.emitEvent('__juce__invoke', { name, params: args, resultId: id });
      });
    },
    on(event, fn) { juce.backend.addEventListener(event, fn); }
  };
}

export const backend: Backend = window.__JUCE__ ? juceBackend() : createMockBackend();
export const isMock = !window.__JUCE__;
