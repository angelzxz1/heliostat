// Escala global: Heliostat se disena a 1600x920 y un plugin suelto a 1760 x (barra + panel); ambos se escalan con la ventana.
export const ui = { scale: 1, bay: 0.7727, w: 1600, h: 920 };

export function applyScale(app: HTMLElement) {
  const s = Math.min(window.innerWidth / ui.w, window.innerHeight / ui.h);
  ui.scale = s > 0 ? s : 1;
  app.style.width = `${ui.w}px`;
  app.style.height = `${ui.h}px`;
  app.style.transform = `scale(${ui.scale})`;
}
