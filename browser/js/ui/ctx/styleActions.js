// The context menu's style, filter, view and tooltip rows.
import { clampThickness, clampPointSize } from '../../core/settings/limits.js';
import { shareDrawing } from '../../core/settings/tabLook.js';
import { viewerRefuses } from '../../core/app/viewerLock.js';

const TINT_PREVIEW_MS = 80;
// A viewer guest's change to what the shared project carries (pair contract §6b): said, and the control put back.
const unlessViewer = (app, prop, field, fn) => (e) => { if (viewerRefuses(app)) e.target[prop] = app[field]; else fn(e); };

export const wireCtxStyleActions = (app, { menu, closeMenu }) => {
  menu.querySelector('#ctx-point-size').addEventListener('input', e => {
    const v = parseInt(e.target.value, 10);
    if (!isNaN(v) && v === clampPointSize(v)) {
      app.pointSize = v;
      const inp = document.getElementById('point-size');
      if (inp) inp.value = v;
      app.renderer.redraw();
    }
  });
  menu.querySelector('#ctx-point-size').addEventListener('change', e => {
    const v = clampPointSize(parseInt(e.target.value, 10) || app.pointSize);
    e.target.value = v; app.pointSize = v;
    const inp = document.getElementById('point-size');
    if (inp) inp.value = v;
    app.renderer.redraw(); app.storage.saveSoon(); shareDrawing(app, 'pointSize');
  });

  menu.querySelector('#ctx-thickness').addEventListener('input', e => {
    const v = parseInt(e.target.value, 10);
    if (!isNaN(v) && v === clampThickness(v)) {
      app.thickness = v;
      const inp = document.getElementById('line-thickness');
      if (inp) inp.value = v;
      app.renderer.redraw();
    }
  });
  menu.querySelector('#ctx-thickness').addEventListener('change', e => {
    const v = clampThickness(parseInt(e.target.value, 10) || app.thickness);
    e.target.value = v; app.thickness = v;
    const inp = document.getElementById('line-thickness');
    if (inp) inp.value = v;
    app.renderer.redraw(); app.storage.saveSoon(); shareDrawing(app, 'thickness');
  });

  document.querySelectorAll('input[name="ctxLineStyle"]').forEach(r => {
    r.addEventListener('change', () => {
      app.style = r.value;
      const sel = document.getElementById('line-style');
      if (sel) sel.value = r.value;
      app.renderer.redraw(); app.storage.saveSoon(); shareDrawing(app, 'style');
    });
  });

  document.querySelectorAll('input[name="ctxFilter"]').forEach(r => {
    r.addEventListener('change', () => app.settings.setImageFilter(r.value));
  });

  // A tint drag previews (its repaint debounced) and commits on release, as one undo step.
  let ctxTintTimer = null;
  const ctxTint = menu.querySelector('#ctx-tint-color');
  ctxTint.addEventListener('input', unlessViewer(app, 'value', 'filterColor', e => {
    app.filterColor = e.target.value;
    const mainPicker = document.getElementById('filter-color');
    if (mainPicker) mainPicker.value = e.target.value;
    clearTimeout(ctxTintTimer);
    ctxTintTimer = setTimeout(() => app.settings.setFilterColor(e.target.value, { persist: false }), TINT_PREVIEW_MS);
  }));
  ctxTint.addEventListener('change', e => {
    clearTimeout(ctxTintTimer);
    app.settings.setFilterColor(e.target.value);
  });

  for (const row of document.querySelectorAll('#ctx-fullscreen-sub [data-fs-kind]')) row.addEventListener('click', () => {
    closeMenu();
    if (typeof app.toggleFullscreen === 'function') app.toggleFullscreen(row.dataset.fsKind);
  });

  menu.querySelector('#ctx-fit-window').addEventListener('click', () => {
    closeMenu();
    if (app && app.zoomPan && typeof app.zoomPan.zoomToFit === 'function') app.zoomPan.zoomToFit();
  });

  menu.querySelector('#ctx-tt-enabled').addEventListener('change', e => {
    app.tooltipEnabled = e.target.checked;
    if (!app.tooltipEnabled) app.tooltip.hide();
    app.storage.saveSoon();
  });
  menu.querySelector('#ctx-tt-page').addEventListener('change', e => {
    app.tooltipShowPage = e.target.checked;
    app.storage.saveSoon();
  });
  menu.querySelector('#ctx-tt-screen').addEventListener('change', e => {
    app.tooltipShowScreen = e.target.checked;
    app.storage.saveSoon();
  });
  menu.querySelector('#ctx-tt-coords').addEventListener('change', e => {
    app.tooltipShowCoords = e.target.checked;
    app.storage.saveSoon();
  });

  // Transformation submenu: formulas — the shared sync (controller.js), so the
  // toolbar pill's .on class stays in step too.
  menu.querySelector('#ctx-allow-formulas').addEventListener('change', unlessViewer(app, 'checked', 'allowFormulas', e => {
    app.allowFormulas = e.target.checked;
    app.settings.syncFormulaUI(e.target.checked);
    if (!e.target.checked) { app.formulaX = ''; app.formulaY = ''; app.settings.showFormulaError(false); }
    app.settings.refreshFormulaCoords();
    app.storage.saveSoon();
  }));
  // Same debounced commit as the toolbar pair, mirroring the other way — one wiring, so
  // both entry points flag errors, persist and sync to peers identically.
  app.settings.wireFormulaInputs({
    x: 'ctx-formula-x', y: 'ctx-formula-y', mirrorX: 'formula-x', mirrorY: 'formula-y',
  });
  menu.addEventListener('mousedown', e => e.stopPropagation());
};
