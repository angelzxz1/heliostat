// Lo comun a las dos ventanas (Heliostat y plugin suelto): menus, dialogos, avisos, historial, presets de equipo.
import { backend, HostState, SlotInfo } from './bridge';
import { MeterState } from './meters';
import { L, lang, setLang, presetLabel } from './i18n';

export class Shell {
  state: HostState | null = null;
  protected dirty = true;
  protected panelId = '';
  protected menu: HTMLDivElement | null = null;

  setState(s: HostState) { this.state = s; this.dirty = true; }

  constructor() {
    window.addEventListener('keydown', (e) => {
      if ((e.target as HTMLElement).tagName === 'INPUT') return;
      if (e.key === 'Escape') this.closeMenu();
      const mod = e.ctrlKey || e.metaKey;
      if (mod && (e.key === 'z' || e.key === 'Z')) { e.preventDefault(); this.history(e.shiftKey ? 'redo' : 'undo'); }
      else if (mod && (e.key === 'y' || e.key === 'Y')) { e.preventDefault(); this.history('redo'); }
    });
    window.addEventListener('pointerdown', (e) => { if (this.menu && !this.menu.contains(e.target as Node)) this.closeMenu(); }, true);
  }

  protected chain(op: string, ...args: any[]) {
    backend.call('rsChain', op, ...args).then((s: HostState) => s && this.setState(s));
  }

  protected flare(op: string, kind: 'amp' | 'ir', extra?: any) {
    const id = this.panelId;
    if (op === 'browse') backend.call('rsFlare', 'browse', id, kind).then((s) => s && this.setState(s));
    else if (op === 'data') backend.call('rsFlare', 'data', id, kind, extra.name, extra.data).then((s) => s && this.setState(s));
    else if (op === 'rename') backend.call('rsFlare', 'rename', id, kind, extra.label).then((s) => s && this.setState(s));
  }

  history(op: 'undo' | 'redo') {
    backend.call('rsHistory', op).then((s: HostState) => s && this.setState(s));
  }

  protected closeMenu() { this.menu?.remove(); this.menu = null; }

  protected openMenu(x: number, y: number, items: [string, () => void, boolean?][]) {
    this.closeMenu();
    const m = document.createElement('div');
    m.className = 'rs-menu';
    m.setAttribute('role', 'menu');
    for (const [label, fn, disabled] of items) {
      if (label === '-') { const hr = document.createElement('div'); hr.className = 'rs-menu-sep'; m.appendChild(hr); continue; }
      const b = document.createElement('button');
      b.textContent = label;
      b.setAttribute('role', 'menuitem');
      if (disabled) b.disabled = true;
      b.addEventListener('click', () => { this.closeMenu(); fn(); });
      m.appendChild(b);
    }
    document.body.appendChild(m);
    let r = m.getBoundingClientRect();
    if (m.scrollHeight > m.clientHeight + 1) {   // ventana baja (plugin suelto de 1U): en columnas en vez de una lista cortada
      m.style.display = 'grid';
      m.style.gridAutoFlow = 'column';
      m.style.gridTemplateRows = `repeat(${Math.max(3, Math.floor((window.innerHeight - 16) / 28))}, auto)`;
      r = m.getBoundingClientRect();
    }
    m.style.left = `${Math.min(x, window.innerWidth - r.width - 4)}px`;
    m.style.top = `${Math.min(y, window.innerHeight - r.height - 4)}px`;
    this.menu = m;
  }

  protected async rackPresetMenu(anchor: HTMLElement, slot: SlotInfo | undefined) {
    if (!slot) return;
    const r = anchor.getBoundingClientRect();
    const list = (await backend.call('rsRackPreset', 'list', slot.id)) as { name: string; factory: boolean }[];
    const rp = (op: string, ...a: any[]) => backend.call('rsRackPreset', op, slot.id, ...a).then((s) => s && this.setState(s));
    const cur = slot.preset ?? '';
    const isUser = list.some((p) => !p.factory && p.name === cur);
    const label = (p: { name: string; factory: boolean }) => (p.factory ? presetLabel(p.name, slot.type) : p.name);
    const rackFactory = list.filter((p) => p.factory).flatMap((p) => [p.name.toUpperCase(), label(p)]);
    const rackSaveAs = () => this.askName(L('SAVE RACK PRESET AS', 'GUARDAR PRESET DEL EQUIPO COMO'), isUser ? cur : '', (n) => {
      rp('save', n).then(() => this.toast(L('PRESET SAVED: ', 'PRESET GUARDADO: ') + n.toUpperCase()));
    }, (n) => rackFactory.includes(n.toUpperCase()) ? L('THAT NAME BELONGS TO A FACTORY PRESET', 'ESE NOMBRE ES DE UN PRESET DE FÁBRICA') : '');
    const items: [string, () => void, boolean?][] = [
      ...list.map((p) => [(p.name === cur ? '● ' : '   ') + label(p) + (p.factory ? '' : L('  · USER', '  · USUARIO')), () => rp('load', p.name)] as [string, () => void]),
      ...(list.length ? [['-', () => {}] as [string, () => void]] : []),
      [L('SAVE', 'GUARDAR'), () => (isUser ? rp('save', cur).then(() => this.toast(L('PRESET SAVED: ', 'PRESET GUARDADO: ') + cur)) : rackSaveAs())],
      [L('SAVE AS…', 'GUARDAR COMO…'), () => rackSaveAs()],
      [L('DELETE', 'BORRAR'), () => rp('delete', cur), !isUser],
      ['-', () => {}],
      [L('RESET TO DEFAULTS', 'REINICIAR AL VALOR POR DEFECTO'), () => this.chain('reset', slot.id)]
    ];
    this.openMenu(r.left, r.bottom + 4, items);
  }

  protected settingsMenu(e: MouseEvent, scales = [0.75, 1, 1.25, 1.5, 2]) {
    const items: [string, () => void, boolean?][] = [
      ...scales.map((s) => [`${L('SCALE', 'ESCALA')} ${Math.round(s * 100)} %`, () => backend.call('rsUi', 'scale', s)] as [string, () => void]),
      ['-', () => {}],
      ...[-14, -18, -20].map((v) => [`${MeterState.vuRef === v ? '● ' : '   '}0 VU = ${v} dBFS`, () => { MeterState.vuRef = v; backend.call('rsUi', 'vuRef', v); }] as [string, () => void]),
      ['-', () => {}],
      ...([['en', 'ENGLISH'], ['es', 'ESPAÑOL']] as const).map(([k, t]) => [(lang === k ? '● ' : '   ') + t, () => void setLang(k)] as [string, () => void])
    ];
    const r = (e.currentTarget as HTMLElement).getBoundingClientRect();
    this.openMenu(r.left, r.bottom + 4, items);
  }

  protected askName(title: string, initial: string, done: (n: string) => void, check?: (n: string) => string) {
    document.querySelector('.rs-ask')?.remove();
    const box = document.createElement('div');
    box.className = 'rs-ask';
    box.innerHTML = `<span>${title}</span>`;
    const input = document.createElement('input');
    input.value = initial;
    input.placeholder = L('NAME', 'NOMBRE');
    const msg = document.createElement('em');
    const row = document.createElement('div');
    row.className = 'rs-ask-row';
    const cancel = document.createElement('button'); cancel.textContent = L('CANCEL', 'CANCELAR');
    const ok = document.createElement('button'); ok.textContent = L('SAVE', 'GUARDAR'); ok.className = 'rs-ask-ok';
    row.append(cancel, ok);
    box.append(input, msg, row);
    document.body.appendChild(box);
    input.focus(); input.select();
    const finish = (save: boolean) => {
      const n = input.value.trim();
      if (save) {
        if (!n) { msg.textContent = L('TYPE A NAME', 'ESCRIBE UN NOMBRE'); input.focus(); return; }
        const err = check?.(n) ?? '';
        if (err) { msg.textContent = err; input.focus(); return; }
      }
      box.remove();
      if (save) done(n);
    };
    input.addEventListener('keydown', (ev) => { if (ev.key === 'Enter') finish(true); if (ev.key === 'Escape') finish(false); ev.stopPropagation(); });
    input.addEventListener('input', () => { msg.textContent = ''; });
    ok.addEventListener('click', () => finish(true));
    cancel.addEventListener('click', () => finish(false));
  }

  /** Aviso breve abajo al centro (preset guardado, borrado...). */
  protected toast(text: string) {
    document.querySelector('.rs-toast')?.remove();
    const t = document.createElement('div');
    t.className = 'rs-toast'; t.textContent = text; t.setAttribute('role', 'status');
    document.body.appendChild(t);
    setTimeout(() => t.remove(), 2600);
  }
}
