import '@fontsource/archivo/latin-800-italic.css';
import '@fontsource/barlow-condensed/latin-500.css';
import '@fontsource/barlow-condensed/latin-600.css';
import '@fontsource/barlow-condensed/latin-700.css';
import '@fontsource/share-tech-mono/latin-400.css';
import './style.css';
import { backend } from './bridge';
import { params } from './store';
import { Host } from './host';
import { UnitHost, unitKey } from './unit';
import { applyScale } from './uiScale';
import { MeterState } from './meters';

const app = document.getElementById('app')!;
const host = unitKey ? new UnitHost(app, unitKey) : new Host(app);
applyScale(app);
window.addEventListener('resize', () => applyScale(app));

backend.on('rsState', (s) => { if (typeof s?.vuRef === 'number') MeterState.vuRef = s.vuRef; host.setState(s); });
backend.on('rsParams', (d) => params.applyDiff(d));
backend.on('rsMeters', (m) => host.meters(m));

backend.call('rsReady').then((r: any) => {
  if (!r) return;
  if (typeof r.state?.vuRef === 'number') MeterState.vuRef = r.state.vuRef;
  params.loadAll(r.params);
  host.setState(r.state);
});

// la pagina no debe comportarse como un documento: sin seleccion de texto ni menu contextual del navegador
document.addEventListener('contextmenu', (e) => e.preventDefault());
document.addEventListener('selectstart', (e) => { if (!(e.target as HTMLElement).closest?.('input')) e.preventDefault(); });

// prueba automatica de interaccion (solo en el navegador con el backend simulado)
import { isMock } from './bridge';
if (isMock && new URLSearchParams(location.search).has('selftest'))
  import('./selftest').then((m) => (host instanceof Host ? m.runSelfTest(host) : m.runUnitSelfTest()));
