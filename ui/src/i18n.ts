// Idioma de la interfaz (ingles o espanol). Se elige en el menu de ajustes; al cambiarlo se recarga la pagina.
//  - Textos escritos en el codigo:      L('SAVE', 'GUARDAR')
//  - Textos de plantillas y racks.json: dc.ts los pasa por tr(), que busca en texts.ts
//  - Nombres puestos por el usuario:    raw(nombre), para que tr() no los toque
import rackPresets from '../../shared/rackpresets.json';
import { EN, ES, EN_FIX, PRESETS, CHAINS } from './texts';
import { backend } from './bridge';

export type Lang = 'en' | 'es';
const valid = (s: unknown): s is Lang => s === 'en' || s === 'es';

// ?lang= (navegador) > lo elegido en esta ventana > lo que manda C++ (ajuste guardado o idioma de Windows)
function initial(): Lang {
  const q = new URLSearchParams(location.search).get('lang'), s = sessionStorage.getItem('rsLang');
  const c = window.__JUCE__?.initialisationData?.rsLang?.[0];
  return valid(q) ? q : valid(s) ? s : valid(c) ? c : 'en';
}
export const lang: Lang = initial();
document.documentElement.lang = lang;

export async function setLang(l: Lang) {
  if (l === lang) return;
  await backend.call('rsUi', 'lang', l);
  sessionStorage.setItem('rsLang', l);
  location.reload();
}

export const L = (en: string, es: string) => (lang === 'es' ? es : en);

const RAW = '\u0001';
export const raw = (s: string) => RAW + s;

const TABLE: Record<string, string> = lang === 'es' ? ES : { ...EN, ...EN_FIX };
/** Traduce un texto de plantilla o de racks.json; `rack` elige el sentido propio de ese equipo ("umbra/BASS"). */
export function tr(s: string, rack = ''): string {
  if (s.includes(RAW)) return s.split(RAW).join('');
  const k = s.trim();
  if (k.length < 2) return s;
  const hit = TABLE[`${rack}/${k}`] ?? TABLE[k];
  if (hit !== undefined) return s.replace(k, () => hit);
  if (lang === 'es' && k.startsWith('MODEL ')) return s.replace('MODEL ', 'MODELO ');
  for (const sep of [' · ', ': ']) if (k.includes(sep)) return s.split(sep).map((x) => tr(x, rack)).join(sep);
  return s;
}
/** Nombre completo de un parametro ("LOW THRESH", "B1 FREQ"): si no esta entero en la tabla, palabra por palabra. */
export function trParam(name: string, rack: string): string {
  const t = tr(name, rack);
  return t !== name ? t : name.split(' ').map((w) => tr(w, rack)).join(' ');
}

const rackNames = rackPresets as unknown as Record<string, { name: string }[]>;
/** Nombre visible de un preset. Solo se traducen los de fabrica; sin `rack`, es una cadena. */
export function presetLabel(name: string, rack?: string): string {
  const factory = rack === undefined ? CHAINS.includes(name) : !!rackNames[rack]?.some((p) => p.name === name);
  const t = factory ? PRESETS[name] : undefined;
  return t ? t[lang === 'es' ? 1 : 0] : name;
}
