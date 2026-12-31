// Mini-motor de plantillas para los .dc.html del prototipo (ver LEEME del prototipo):
//   {{expr}} en texto y atributos, onClick="{{fn}}", <sc-if value>, <sc-for list as>.
// Se compila una vez a DOM real; cada render solo toca los enlaces cuyo valor cambio.

import { tr } from './i18n';

type Scope = Record<string, any>;

/** Resuelve "a.b.c" contra el ambito; acepta literales true/false/numeros. */
export function evalExpr(expr: string, scope: Scope): any {
  const e = expr.trim();
  if (e === 'true') return true;
  if (e === 'false') return false;
  if (/^-?\d+(\.\d+)?$/.test(e)) return parseFloat(e);
  let v: any = scope;
  for (const part of e.split('.')) {
    if (v == null) return undefined;
    v = v[part];
  }
  return v;
}

const RE = /\{\{([^}]*)\}\}/g;
const hasBinding = (s: string | null) => !!s && s.includes('{{');

function interpolate(src: string, scope: Scope): string {
  return src.replace(RE, (_, e) => {
    const v = evalExpr(e, scope);
    return v == null ? '' : String(v);
  });
}

/** Como interpolate, pero traduce cada parte: lo fijo y cada valor por separado (los nombres del usuario llegan con raw()). */
function interpolateText(src: string, scope: Scope, rack: string): string {
  return src.split(/(\{\{[^}]*\}\})/).map((part) => {
    if (!part.startsWith('{{')) return tr(part, rack);
    const v = evalExpr(part.slice(2, -2), scope);
    return v == null ? '' : tr(String(v), rack);
  }).join('');
}

/** Etiqueta un elemento como control: lo usa controls.ts para la interaccion. */
export interface CtlRef { obj: any }

interface Binding { update(scope: Scope): void; dispose?(): void }

class Block {
  nodes: Node[] = [];
  bindings: Binding[] = [];
  scope: Scope = {};
  constructor(template: DocumentFragment, private rack: string) {
    const frag = template.cloneNode(true) as DocumentFragment;
    this.compileChildren(frag);
    this.nodes = Array.from(frag.childNodes);
    this.frag = frag;
  }
  frag: DocumentFragment | null;

  private compileChildren(parent: Node) {
    for (const n of Array.from(parent.childNodes)) this.compileNode(n);
  }

  private compileNode(n: Node) {
    if (n.nodeType === Node.TEXT_NODE) {
      const src = n.textContent ?? '';
      if (hasBinding(src)) {
        let last: string | null = null;
        this.bindings.push({ update: (s) => { const v = interpolateText(src, s, this.rack); if (v !== last) { n.textContent = v; last = v; } } });
      } else { const v = tr(src, this.rack); if (v !== src) n.textContent = v; if (/^\s*MODELO? /.test(v)) n.parentElement?.classList.add('rs-nowrap'); }
      return;
    }
    if (n.nodeType !== Node.ELEMENT_NODE) return;
    const el = n as Element;
    const tag = el.tagName.toLowerCase();

    if (tag === 'sc-if' || tag === 'sc-for') {
      const anchor = document.createComment(tag);
      const end = document.createComment('/' + tag);
      const tpl = document.createDocumentFragment();
      while (el.firstChild) tpl.appendChild(el.firstChild);
      const parent = el.parentNode!;
      parent.insertBefore(anchor, el);
      parent.insertBefore(end, el);
      parent.removeChild(el);
      if (tag === 'sc-if') this.bindings.push(new IfBinding(el.getAttribute('value') ?? '', tpl, end, this.rack));
      else this.bindings.push(new ForBinding(el.getAttribute('list') ?? '', el.getAttribute('as') ?? 'item', tpl, end, this.rack));
      return;
    }

    for (const attr of Array.from(el.attributes)) {
      let name = attr.name;
      const src = attr.value;
      const isText = name === 'aria-label' || name === 'title';
      if (!hasBinding(src)) { if (isText) el.setAttribute(name, tr(src, this.rack)); continue; }
      if (name.startsWith('data-dcb-')) { el.removeAttribute(name); name = name.slice(9); }
      if (name === 'onclick') {
        el.removeAttribute(name);
        const expr = src.replace(/^\s*\{\{|\}\}\s*$/g, '');
        let scope: Scope = {};
        this.bindings.push({ update: (s) => { scope = s; } });
        el.addEventListener('click', (ev) => {
          const fn = evalExpr(expr, scope);
          if (typeof fn === 'function') { ev.stopPropagation(); fn(ev); }
        });
        continue;
      }
      // marcas de control: perillas (estilo con X.deg) e interruptores (aria-pressed con X.pressed)
      const knob = name === 'style' ? /\{\{\s*([\w.]+)\.deg\s*\}\}/.exec(src) : null;
      const press = name === 'aria-pressed' ? /\{\{\s*([\w.]+)\.pressed\s*\}\}/.exec(src) : null;
      const mark = knob ?? press;
      let markEl: any = null;
      if (knob) {
        // el elemento que gira esta dentro del faldon; la zona de agarre es la caja con la escala
        const cap = el.parentElement;
        markEl = cap?.parentElement && cap.parentElement.querySelector(':scope > svg') ? cap.parentElement : cap;
        if (markEl) markEl.dataset.kind = 'knob';
      } else if (press) {
        markEl = el;
        (el as HTMLElement).dataset.kind = (el as HTMLElement).dataset.kind ?? 'toggle';
      }
      let last: string | null = null;
      this.bindings.push({
        update: (s) => {
          const v = isText ? interpolateText(src, s, this.rack) : interpolate(src, s);
          if (v !== last) { el.setAttribute(name, v); last = v; }
          if (mark && markEl) markEl.__ctl = evalExpr(mark[1], s);
        }
      });
    }
    this.compileChildren(el);
  }

  update(scope: Scope) {
    this.scope = scope;
    for (const b of this.bindings) b.update(scope);
  }
  insertBefore(ref: Node) {
    const parent = ref.parentNode!;
    if (this.frag) { parent.insertBefore(this.frag, ref); this.frag = null; }
    else for (const n of this.nodes) parent.insertBefore(n, ref);
  }
  remove() {
    for (const n of this.nodes) n.parentNode?.removeChild(n);
    this.frag = null;
  }
}

class IfBinding implements Binding {
  block: Block | null = null;
  constructor(private expr: string, private tpl: DocumentFragment, private end: Comment, private rack: string) {}
  update(scope: Scope) {
    const on = !!evalExpr(this.expr.replace(/^\s*\{\{|\}\}\s*$/g, ''), scope);
    if (on && !this.block) { this.block = new Block(this.tpl, this.rack); this.block.update(scope); this.block.insertBefore(this.end); }
    else if (on && this.block) this.block.update(scope);
    else if (!on && this.block) { this.block.remove(); this.block = null; }
  }
}

class ForBinding implements Binding {
  blocks: Block[] = [];
  constructor(private expr: string, private as: string, private tpl: DocumentFragment, private end: Comment, private rack: string) {}
  update(scope: Scope) {
    const list = evalExpr(this.expr.replace(/^\s*\{\{|\}\}\s*$/g, ''), scope);
    const items: any[] = Array.isArray(list) ? list : [];
    while (this.blocks.length > items.length) this.blocks.pop()!.remove();
    items.forEach((item, i) => {
      const s = Object.create(scope);
      s[this.as] = item;
      s.$index = i;
      let b = this.blocks[i];
      if (!b) { b = new Block(this.tpl, this.rack); this.blocks.push(b); b.update(s); b.insertBefore(this.end); }
      else b.update(s);
    });
  }
}

/** Extrae el cuerpo de <x-dc> (sin <helmet>) de un .dc.html. */
export function extractBody(html: string): string {
  const m = /<x-dc>([\s\S]*?)<\/x-dc>/.exec(html);
  let body = m ? m[1] : html;
  body = body.replace(/<helmet>[\s\S]*?<\/helmet>/, '');
  // los atributos SVG con {{...}} se aparcan como data-dcb-* para que el navegador no los valide al parsear
  body = body.replace(/\s(d|transform|points|x|y|x1|x2|y1|y2|cx|cy|r|width|height|fill|stroke|stroke-width|stroke-dasharray|stroke-opacity|opacity|text-anchor)="([^"]*\{\{[^"]*)"/g, ' data-dcb-$1="$2"');
  return body;
}

export class View {
  root: HTMLElement;
  private block: Block;
  constructor(html: string, prepare?: (root: HTMLElement) => void, rack = '') {
    const holder = document.createElement('div');
    holder.innerHTML = extractBody(html);
    const first = holder.firstElementChild as HTMLElement;
    prepare?.(first);
    const frag = document.createDocumentFragment();
    frag.appendChild(first);
    this.block = new Block(frag, rack);
    this.root = this.block.nodes.find((n) => n.nodeType === Node.ELEMENT_NODE) as HTMLElement;
  }
  mount(parent: HTMLElement) {
    const marker = document.createComment('view');
    parent.appendChild(marker);
    this.block.insertBefore(marker);
    parent.removeChild(marker);
  }
  update(vals: Scope) { this.block.update(vals); }
  unmount() { this.block.remove(); }
}
