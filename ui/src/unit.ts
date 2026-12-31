// Ventana de un plugin suelto: una barra con preset e historial, y el equipo a tamano completo, sin el rack vacio de alrededor.
import { View } from './dc';
import { MeterMsg, SlotInfo } from './bridge';
import { BY_KEY } from './spec';
import { params } from './store';
import { RackPanel } from './panel';
import { Shell } from './shell';
import { VIEWS } from './racks/views';
import { ui } from './uiScale';
import { L, raw, presetLabel } from './i18n';

const BAR_H = 48, MARGIN = 24;   // igual que RackSuiteEditor (unitBar, unitMargin)

const BAR = `<div class="rs-unit">
<div class="rs-unit-bar">
<div class="rs-unit-id"><span class="rs-unit-tile" style="background: {{color}}"><svg width="22" height="22" viewBox="0 0 40 40" aria-hidden="true"><path d="{{gf}}" fill="{{ink}}"></path><path d="{{gs}}" fill="none" stroke="{{ink}}" stroke-width="2.6" stroke-linecap="round" stroke-linejoin="round"></path></svg></span>
<strong>{{name}}</strong><span>{{type}}</span></div>
<div class="rs-unit-mid"><button data-unit="undo" class="rs-hbtn" aria-label="${L('Undo', 'Deshacer')} (Ctrl+Z)" title="${L('Undo', 'Deshacer')} (Ctrl+Z)" style="opacity: {{undoOp}}">↶</button><button data-unit="redo" class="rs-hbtn" aria-label="${L('Redo', 'Rehacer')} (Ctrl+Shift+Z)" title="${L('Redo', 'Rehacer')} (Ctrl+Shift+Z)" style="opacity: {{redoOp}}">↷</button>
<button data-unit="preset" class="rs-rpchip rs-unit-preset" aria-label="${L('Rack presets', 'Presets del equipo')}"><span class="rs-rpk">PRESET</span>{{presetText}} ▾</button></div>
<div class="rs-unit-end"><button data-unit="bypass" class="rs-unit-btn" aria-pressed="{{bypassed}}">BYPASS</button><button data-unit="menu" class="rs-unit-btn" aria-label="${L('Interface settings', 'Ajustes de la interfaz')}">${L('SETTINGS', 'AJUSTES')} ▾</button></div>
</div>
<div class="rs-unit-view"><div data-unit="panel" class="rs-unit-panel"></div></div>
</div>`;

export class UnitHost extends Shell {
  private view = new View(BAR);
  private panel: RackPanel | null = null;

  constructor(app: HTMLElement, private key: string) {
    super();
    const u = VIEWS[key].u;
    ui.w = 1600 + 2 * MARGIN; ui.h = BAR_H + 148 * u + 2 * MARGIN; ui.bay = 1;
    this.view.mount(app);
    // la plantilla dibuja el equipo en (80, 112), o (80, 38) si es de 3U, con rack vacio alrededor: se recorta al equipo
    const crop = this.view.root.querySelector('[data-unit="panel"]') as HTMLElement;
    crop.style.left = `${MARGIN - 80}px`;
    crop.style.top = `${MARGIN - (u === 3 ? 38 : 112)}px`;
    params.onChange(() => (this.dirty = true));
    const on = (id: string, fn: (e: MouseEvent) => void) => this.view.root.querySelector(`[data-unit="${id}"]`)!.addEventListener('click', (e) => fn(e as MouseEvent));
    on('undo', () => this.history('undo'));
    on('redo', () => this.history('redo'));
    on('preset', (e) => this.rackPresetMenu(e.currentTarget as HTMLElement, this.slot()));
    on('bypass', () => { const s = this.slot(); if (s) this.chain('bypass', s.id); });
    on('menu', (e) => this.settingsMenu(e, [0.5, 0.7, 0.85, 1, 1.25]));
    const loop = () => { if (this.dirty) { this.dirty = false; this.render(); } requestAnimationFrame(loop); };
    requestAnimationFrame(loop);
  }

  private slot(): SlotInfo | undefined { return this.state?.segs.pre[0]; }

  meters(m: MeterMsg) {
    this.panel?.meters.update(m.m && m.m.target === this.panelId ? m.m : undefined);
    this.dirty = true;
  }

  private render() {
    const s = this.slot();
    if (!s) return;
    const t = BY_KEY[this.key];
    this.view.update({
      color: t.color, ink: t.ink, gf: t.gf || 'M0 0', gs: t.gs || 'M0 0', name: `${t.name.toUpperCase()} ${t.code}`, type: t.type,
      undoOp: this.state!.canUndo ? 1 : 0.35, redoOp: this.state!.canRedo ? 1 : 0.35,
      presetText: s.preset ? raw(presetLabel(s.preset, s.type) + (s.presetDirty ? ' *' : '')) : '—',
      bypassed: params.bypass[s.pool] >= 0.5 ? 'true' : 'false'
    });
    if (!this.panel) {
      this.panelId = s.id;
      this.panel = new RackPanel(this.key, s.pool, { flare: (op, kind, extra) => this.flare(op, kind, extra) });
      this.panel.view.mount(this.view.root.querySelector('[data-unit="panel"]') as HTMLElement);
    }
    this.panel.files = { amp: s.amp, ir: s.ir };
    this.panel.render();
  }
}

/** Clave del equipo si esta pagina es la de un plugin suelto ('' = Heliostat). En el navegador: ?unit=solstice. */
export const unitKey: string = (window.__JUCE__ ? window.__JUCE__.initialisationData?.rsUnit?.[0] : new URLSearchParams(location.search).get('unit')) || '';
