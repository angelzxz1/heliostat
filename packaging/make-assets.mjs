// Genera el icono de la aplicacion con el sol de la insignia (DISENO.md §2.4), sin degradados ni glow.
// Uso: node packaging/make-assets.mjs   (usa Edge sin ventana para dibujar los SVG)
import { execFileSync } from 'node:child_process';
import { writeFileSync, readFileSync, mkdtempSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join, dirname } from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';

const out = join(dirname(fileURLToPath(import.meta.url)), 'assets');
const edge = join(process.env['ProgramFiles(x86)'], 'Microsoft/Edge/Application/msedge.exe');
const tmp = mkdtempSync(join(tmpdir(), 'rs-assets-'));
const plate = '#222120';
const sun = (x, y, w, bands = true) => `<svg x="${x}" y="${y}" width="${w}" height="${w * 42 / 66}" viewBox="0 0 66 42">
<path d="M5 36 A28 28 0 0 1 61 36 Z" fill="#D8913C"/>${bands ? `<g fill="${plate}"><rect y="22" width="66" height="2"/><rect y="27.5" width="66" height="2.5"/><rect y="32.5" width="66" height="4"/></g>` : ''}
<rect x="2" y="38.5" width="62" height="${bands ? 1.5 : 3}" fill="#E2DED4"/></svg>`;

function render(svg, w, h, name) {
  const html = join(tmp, name + '.html'), png = join(tmp, name + '.png');
  writeFileSync(html, `<!doctype html><style>html,body{margin:0;background:transparent;overflow:hidden}svg{display:block}</style>${svg}`);
  execFileSync(edge, ['--headless=new', '--disable-gpu', '--hide-scrollbars', '--no-first-run', `--user-data-dir=${join(tmp, 'p')}`,
    '--force-device-scale-factor=1', '--default-background-color=00000000', `--window-size=${w},${h}`, `--screenshot=${png}`, pathToFileURL(html).href], { stdio: 'ignore' });
  return readFileSync(png);
}
// Cada tamano del icono se dibuja por separado para que quede nitido; por debajo de 32 px, sin bandas
const icon = (s) => `<svg xmlns="http://www.w3.org/2000/svg" width="${s}" height="${s}" viewBox="0 0 100 100"><rect width="100" height="100" rx="16" fill="${plate}"/>${sun(9, 23, 82, s >= 32)}</svg>`;
const sizes = [16, 24, 32, 48, 64, 128, 256];
const pngs = sizes.map((s) => render(icon(s), s, s, 'i' + s));
pngs.forEach((p, i) => { const w = p.readUInt32BE(16), h = p.readUInt32BE(20); if (w !== sizes[i] || h !== sizes[i]) throw new Error(`icono ${sizes[i]}: ${w}x${h}`); });
const head = Buffer.alloc(6 + 16 * sizes.length); head.writeUInt16LE(1, 2); head.writeUInt16LE(sizes.length, 4);
let off = head.length;
sizes.forEach((s, i) => { const o = 6 + 16 * i; head[o] = head[o + 1] = s & 255; head.writeUInt16LE(1, o + 4); head.writeUInt16LE(32, o + 6);
  head.writeUInt32LE(pngs[i].length, o + 8); head.writeUInt32LE(off, o + 12); off += pngs[i].length; });
writeFileSync(join(out, 'heliostat.ico'), Buffer.concat([head, ...pngs]));
writeFileSync(join(out, 'icon-512.png'), render(icon(512), 512, 512, 'i512'));
rmSync(tmp, { recursive: true, force: true, maxRetries: 10, retryDelay: 200 });
console.log('icono listo');
