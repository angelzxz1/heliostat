// Un equipo montado: plantilla preparada + valores en vivo + interaccion (DISENO.md §11).
import { View } from './dc';
import { VIEWS, RackView, Ctx, FileView } from './racks/views';
import { RackSpec, ParamSpec, specFor, format, positionForIndex, indexAt } from './spec';
import { MeterState } from './meters';
import { params, Target } from './store';
import { ui } from './uiScale';
import { trParam } from './i18n';
import { createScreen, Screen } from './screens/touch';

/** Estado local de cada panel (banda elegida...), por destino: sobrevive al cambiar de equipo seleccionado. */
const LOCAL = new Map<string, Record<string, any>>();

const SEL_IDS: Record<string, string> = { division: 'div' };

/** Interruptor estatico de la plantilla (POWER, EQ IN): se enlaza a un objeto de valores. */
function bindStaticToggle(btn: Element, obj: string) {
  btn.setAttribute('aria-pressed', `{{${obj}.pressed}}`);
  btn.querySelectorAll('g[transform]').forEach((g) => {
    // se aparca como data-dcb-transform para que el navegador no valide "{{...}}" (dc.ts lo enlaza igual)
    const which = g.querySelector('ellipse[cx="26.5"]') ? 'shadow' : g.querySelector('path') ? 'rot' : g.querySelector('ellipse[cx="20"]') ? 'tip' : '';
    if (!which) return;
    g.removeAttribute('transform');
    g.setAttribute('data-dcb-transform', `{{${obj}.${which}}}`);
  });
  btn.querySelectorAll('span[style*="#d58a2e"]').forEach((s) => {
    s.setAttribute('style', (s.getAttribute('style') ?? '').replace('#d58a2e', `{{${obj}.lamp}}`));
  });
}

const norm = (s: string) => s.replace(/\s+/g, '').toUpperCase();

/** Ajustes de la plantilla del prototipo para hacerla operable (sin cambiar su aspecto). */
function prepare(root: HTMLElement, spec: RackSpec) {
  const power = root.querySelector('button[aria-label="Power"]');
  if (power) bindStaticToggle(power, '__power');
  const eq = root.querySelector('button[aria-label="EQ in"], button[aria-label="Side listen"]');   // Horizon / Parallax
  if (eq) bindStaticToggle(eq, '__eq_in');
  const mt = root.querySelector('button[aria-label="Meter type: VU or LED"]');
  if (mt) { mt.removeAttribute('onclick'); mt.setAttribute('aria-pressed', '{{__meter.pressed}}'); }

  root.querySelectorAll('[aria-label*="selector set to"]').forEach((el) => {
    const label = el.getAttribute('aria-label')!;
    const word = label.split(' selector')[0].trim().split(' ').pop()!.toLowerCase();
    const id = SEL_IDS[word] ?? word;
    const p = spec.params.find((q) => q.id === id);
    if (!p) return;
    const he = el as HTMLElement;
    he.dataset.ctl = id; he.dataset.kind = 'sel';
    he.setAttribute('role', 'radiogroup');
    he.setAttribute('aria-label', `{{__sel_${id}.aria}}`);
    he.querySelectorAll('span').forEach((s) => {
      const i = p.options.findIndex((o) => norm(o) === norm(s.textContent ?? ''));
      if (i < 0) return;
      s.setAttribute('style', (s.getAttribute('style') ?? '').replace(/color:\s*#[0-9A-Fa-f]{6}/, `color: {{__sel_${id}.c${i}}}`));
      (s as HTMLElement).dataset.opt = String(i);
    });
    he.querySelectorAll('[style*="rotate("]').forEach((r) => {
      r.setAttribute('style', (r.getAttribute('style') ?? '').replace(/rotate\([^)]*\)/, `rotate({{__sel_${id}.deg}}deg)`));
    });
  });
  // los botones "girar a la izquierda/derecha" del prototipo se reemplazan por la interaccion real
  root.querySelectorAll('button').forEach((b) => {
    if (/girar a la|posición (anterior|siguiente)/.test(b.getAttribute('aria-label') ?? '')) b.remove();
  });
  // opciones de selectores impresas en SVG (Prism MODO / SLOPE): clic directo elige la posicion
  root.querySelectorAll('text[fill*="{{"]').forEach((t) => {
    const m = /\{\{\s*(\w+)\.c(\d)\s*\}\}/.exec(t.getAttribute('fill') ?? '');
    if (m) { (t as SVGElement).dataset.opt = m[2]; (t as SVGElement).style.cursor = 'pointer'; }
  });
}

export interface PanelHooks {
  flare?: (op: string, kind: 'amp' | 'ir', extra?: any) => void;
}

interface Hit { el: HTMLElement; ctl: string; kind: string }

export class RackPanel {
  view: View;
  spec: RackSpec;
  rv: RackView;
  meters = new MeterState();
  files: { amp?: FileView; ir?: FileView } = {};
  private tip: HTMLElement;
  private lastParamsVersion = -1;
  local: Record<string, any>;
  screen: Screen | null = null;

  constructor(public key: string, public target: Target, private hooks: PanelHooks = {}) {
    this.rv = VIEWS[key];
    this.spec = specFor(key);
    const html = this.rv.patch ? this.rv.patch(this.rv.html) : this.rv.html;
    this.view = new View(html, (root) => prepare(root, this.spec), key);
    this.tip = document.createElement('div');
    this.tip.className = 'rs-tip';
    const lk = `${key}:${target}`;
    if (!LOCAL.has(lk)) LOCAL.set(lk, {});
    this.local = LOCAL.get(lk)!;
    this.attach(this.view.root);
    const host = this.view.root.querySelector('[data-screen]') as HTMLElement | null;
    if (this.rv.screen && host) {
      this.screen = createScreen(this.rv.screen, host, {
        spec: this.spec, local: this.local,
        pos: (id) => this.pos(id),
        setPos: (id, v) => this.set(id, v),
        gesture: (id, b) => this.gesture(id, b),
        meters: () => this.meters.view,
        changed: () => this.render()
      });
    }
  }

  dispose() { this.screen?.dispose(); this.tip.remove(); }

  get root() { return this.view.root; }

  pos(id: string): number {
    const i = this.spec.params.findIndex((p) => p.id === id);
    return i < 0 ? 0 : params.get(this.target, i, this.spec.params[i].def);
  }
  private p(id: string): ParamSpec { return this.spec.params.find((q) => q.id === id)!; }
  private set(id: string, v: number) {
    const i = this.spec.params.findIndex((p) => p.id === id);
    if (i >= 0) params.set(this.target, i, Math.max(0, Math.min(1, v)));
  }
  private gesture(id: string, begin: boolean) {
    const i = this.spec.params.findIndex((p) => p.id === id);
    if (i >= 0) params.gesture(this.target, i, begin);
  }

  render() {
    const ctx: Ctx = { spec: this.spec, pos: (id) => this.pos(id), m: this.meters.view, files: this.files, local: this.local };
    this.view.update(this.rv.render(ctx));
    this.screen?.draw();
    if (params.version !== this.lastParamsVersion) { this.lastParamsVersion = params.version; this.updateAria(); }
  }

  private updateAria() {
    this.root.querySelectorAll<HTMLElement>('[data-kind="knob"]').forEach((el) => {
      const ctl = (el as any).__ctl?.ctl as string | undefined;
      if (!ctl) return;
      const p = this.p(ctl);
      if (!p) return;
      el.tabIndex = 0;
      el.setAttribute('role', 'slider');
      el.setAttribute('aria-label', trParam(p.name, this.key));
      el.setAttribute('aria-valuemin', '0'); el.setAttribute('aria-valuemax', '100');
      el.setAttribute('aria-valuenow', String(Math.round(this.pos(ctl) * 100)));
      el.setAttribute('aria-valuetext', format(p, this.pos(ctl)));
    });
    this.root.querySelectorAll<HTMLElement>('[data-kind="sel"],[data-kind="toggle"],[data-kind="cart"]').forEach((el) => { el.tabIndex = 0; });
  }

  // ---------------------------------------------------------------------------
  private hit(t: EventTarget | null): Hit | null {
    let el = t as HTMLElement | null;
    while (el && el !== this.root.parentElement) {
      const c = (el as any).__ctl;
      if (c && c.ctl) return { el, ctl: c.ctl, kind: el.dataset.kind ?? 'knob' };
      if (el.dataset?.ctl) return { el, ctl: el.dataset.ctl, kind: el.dataset.kind ?? 'toggle' };
      el = el.parentElement;
    }
    return null;
  }

  private showTip(h: Hit) {
    const p = this.p(h.ctl);
    if (!p) return;
    const r = h.el.getBoundingClientRect();
    this.tip.textContent = format(p, this.pos(h.ctl));
    if (!this.tip.isConnected) document.body.appendChild(this.tip);
    this.tip.style.left = `${r.left + r.width / 2}px`;
    this.tip.style.top = `${r.top - 6}px`;
    this.tip.style.display = 'block';
  }
  private hideTip() { this.tip.style.display = 'none'; }

  private stepSel(id: string, d: number) {
    const p = this.p(id);
    const i = Math.max(0, Math.min(p.options.length - 1, indexAt(p, this.pos(id)) + d));
    this.gesture(id, true); this.set(id, positionForIndex(p, i)); this.gesture(id, false);
  }

  private attach(root: HTMLElement) {
    let drag: { h: Hit; y: number; x: number; start: number; acc: number; moved: boolean; down: EventTarget | null } | null = null;
    // un selector de dos posiciones dibujado como palanca (VU/LED) se comporta como toggle
    const kindOf = (h: Hit, p: ParamSpec) => (p.kind === 'toggle' || (h.kind === 'toggle' && p.kind === 'sel') ? 'toggle' : p.kind);
    const flip = (h: Hit) => { this.gesture(h.ctl, true); this.set(h.ctl, this.pos(h.ctl) >= 0.5 ? 0 : 1); this.gesture(h.ctl, false); };

    root.addEventListener('pointerdown', (e) => {
      if (e.button !== 0) return;
      const h = this.hit(e.target);
      if (!h) return;
      const p = this.p(h.ctl);
      if (h.kind === 'cart' || !p) return;
      if (kindOf(h, p) === 'toggle') {
        if (p.momentary) {
          e.preventDefault();
          this.gesture(h.ctl, true); this.set(h.ctl, 1);
          const up = () => { this.set(h.ctl, 0); this.gesture(h.ctl, false); window.removeEventListener('pointerup', up); };
          window.addEventListener('pointerup', up);
        }
        return;   // los toggles cambian en 'click'
      }
      e.preventDefault();
      if (p.kind === 'knob' && e.altKey) { this.gesture(h.ctl, true); this.set(h.ctl, p.def); this.gesture(h.ctl, false); return; }
      (h.el as HTMLElement).setPointerCapture?.(e.pointerId);
      drag = { h, y: e.clientY, x: e.clientX, start: this.pos(h.ctl), acc: 0, moved: false, down: e.target };
      this.gesture(h.ctl, true);
      if (p.kind === 'knob') this.showTip(h);
    });

    root.addEventListener('pointermove', (e) => {
      if (!drag) return;
      const p = this.p(drag.h.ctl);
      const s = ui.scale;
      const dy = (drag.y - e.clientY) / s, dx = (e.clientX - drag.x) / s;
      if (Math.abs(dy) + Math.abs(dx) > 3) drag.moved = true;
      if (p.kind === 'knob') {
        const fine = e.shiftKey || e.ctrlKey || e.metaKey ? 0.1 : 1;
        drag.acc += ((drag.y - e.clientY) / s / 200) * fine;
        drag.y = e.clientY;
        let v = Math.max(0, Math.min(1, drag.start + drag.acc));
        if (p.law === 'step') v = Math.round(v * 4) / 4;
        this.set(drag.h.ctl, v);
        this.showTip(drag.h);
      } else if (p.kind === 'sel') {
        // arrastre horizontal o vertical: salta de posicion cada 24 px
        const d = Math.abs(dx) > Math.abs(dy) ? dx : dy;
        const n = p.options.length;
        const i0 = indexAt(p, drag.start);
        const i = Math.max(0, Math.min(n - 1, i0 + Math.trunc(d / 24)));
        this.set(drag.h.ctl, positionForIndex(p, i));
      }
    });

    const end = (e: PointerEvent) => {
      if (!drag) return;
      const { h, moved, down } = drag;
      const p = this.p(h.ctl);
      drag = null;
      this.hideTip();
      if (p.kind === 'sel' && !moved) {
        // clic: sobre el nombre de una posicion la elige; si no, mitad izquierda/derecha
        const opt = (down as HTMLElement | null)?.closest?.('[data-opt]') as HTMLElement | null;
        if (opt && h.el.contains(opt)) this.set(h.ctl, positionForIndex(p, parseInt(opt.dataset.opt!, 10)));
        else {
          const r = h.el.getBoundingClientRect();
          const i = indexAt(p, this.pos(h.ctl)) + (e.clientX < r.left + r.width / 2 ? -1 : 1);
          this.set(h.ctl, positionForIndex(p, Math.max(0, Math.min(p.options.length - 1, i))));
        }
      }
      this.gesture(h.ctl, false);
    };
    root.addEventListener('pointerup', end);
    root.addEventListener('pointercancel', end);

    root.addEventListener('click', (e) => {
      const h = this.hit(e.target);
      if (!h) return;
      if (h.kind === 'cart') { this.hooks.flare?.('browse', h.ctl as 'amp' | 'ir'); return; }
      const p = this.p(h.ctl);
      if (!p || kindOf(h, p) !== 'toggle' || p.momentary) return;
      e.preventDefault();
      flip(h);
    });

    root.addEventListener('dblclick', (e) => {
      const h = this.hit(e.target);
      if (!h) return;
      if (h.kind === 'cart') { this.renameCartridge(h); return; }
      const p = this.p(h.ctl);
      if (p?.kind === 'knob') { this.gesture(h.ctl, true); this.set(h.ctl, p.def); this.gesture(h.ctl, false); }
    });

    let wheelTimer: number | undefined;
    root.addEventListener('wheel', (e) => {
      const h = this.hit(e.target);
      if (!h) return;
      const p = this.p(h.ctl);
      if (!p || kindOf(h, p) === 'toggle') return;
      e.preventDefault();
      const dir = e.deltaY < 0 ? 1 : -1;
      if (p.kind === 'sel') { this.stepSel(h.ctl, dir); return; }
      if (wheelTimer === undefined) this.gesture(h.ctl, true);
      window.clearTimeout(wheelTimer);
      const step = p.law === 'step' ? 0.25 : (e.shiftKey || e.ctrlKey || e.metaKey ? 0.001 : 0.01);
      this.set(h.ctl, this.pos(h.ctl) + dir * step);
      this.showTip(h);
      wheelTimer = window.setTimeout(() => { this.gesture(h.ctl, false); this.hideTip(); wheelTimer = undefined; }, 400);
    }, { passive: false });

    root.addEventListener('keydown', (e) => {
      const h = this.hit(e.target);
      if (!h) return;
      const p = this.p(h.ctl);
      if (h.kind === 'cart' && (e.key === 'Enter' || e.key === ' ')) { e.preventDefault(); this.hooks.flare?.('browse', h.ctl as 'amp' | 'ir'); return; }
      if (!p) return;
      const up = e.key === 'ArrowUp' || e.key === 'ArrowRight', down = e.key === 'ArrowDown' || e.key === 'ArrowLeft';
      if (kindOf(h, p) === 'toggle' && (e.key === 'Enter' || e.key === ' ')) { e.preventDefault(); flip(h); } else if ((up || down) && p.kind === 'sel') { e.preventDefault(); this.stepSel(h.ctl, up ? 1 : -1); }
      else if ((up || down) && p.kind === 'knob') {
        e.preventDefault();
        const step = p.law === 'step' ? 0.25 : e.shiftKey ? 0.001 : 0.01;
        this.gesture(h.ctl, true); this.set(h.ctl, this.pos(h.ctl) + (up ? step : -step)); this.gesture(h.ctl, false);
      }
    });

    // soltar un archivo .nam / .wav sobre Flare lo carga en su bahia
    root.addEventListener('dragover', (e) => { if (this.key === 'flare') e.preventDefault(); });
    root.addEventListener('drop', (e) => {
      if (this.key !== 'flare') return;
      e.preventDefault();
      const f = e.dataTransfer?.files?.[0];
      if (!f) return;
      const kind = /\.nam$/i.test(f.name) ? 'amp' : /\.(wav|aiff?)$/i.test(f.name) ? 'ir' : null;
      if (!kind) return;
      const reader = new FileReader();
      reader.onload = () => {
        const b64 = String(reader.result).split(',')[1] ?? '';
        this.hooks.flare?.('data', kind, { name: f.name, data: b64 });
      };
      reader.readAsDataURL(f);
    });
  }

  private renameCartridge(h: Hit) {
    const kind = h.ctl as 'amp' | 'ir';
    const f = this.files[kind];
    if (!f || !f.file) return;
    const r = h.el.getBoundingClientRect();
    const input = document.createElement('input');
    input.className = 'rs-rename';
    input.value = f.label;
    input.style.left = `${r.left + 16 * ui.scale * ui.bay}px`;
    input.style.top = `${r.top + r.height / 2 - 14}px`;
    input.style.width = `${r.width * 0.68}px`;
    document.body.appendChild(input);
    input.focus(); input.select();
    let done = false;
    const finish = (ok: boolean) => {
      if (done) return; done = true;
      if (ok && input.value.trim()) this.hooks.flare?.('rename', kind, { label: input.value.trim() });
      input.remove();
    };
    input.addEventListener('keydown', (e) => { if (e.key === 'Enter') finish(true); if (e.key === 'Escape') finish(false); e.stopPropagation(); });
    input.addEventListener('blur', () => finish(true));
  }
}
