import { setVal, cmToUnit } from '../../utils.js';
import { normalizePageSize } from './units.js';
import { paintTintControls, paintCustomSizeGroup, paintPageFitControls } from '../../ui/settings/settingMirrors.js';
import { PAGE_FIT_MODES, PAGE_ANCHORS } from '../parse/pageFit.js';
import { CHANGE, changed } from '../app/changes.js';
import { storedSize } from './limits.js';

// The numeric parsers return undefined on NaN to ABORT the set.
const toInt = n => { const v = parseInt(n, 10); return Number.isNaN(v) ? undefined : v; };
const toNum = n => { const v = parseFloat(n); return Number.isNaN(v) ? undefined : v; };
const toStr = v => String(v);
const clamped = (clamp) => (n) => { const v = toInt(n); return v === undefined ? undefined : clamp(v); };

// A table key in any case ('topleft' → 'topLeft'); anything else throws.
const tableKey = (keys, what) => {
  const byLower = Object.fromEntries(keys.map((k) => [k.toLowerCase(), k]));
  return (v) => {
    const k = byLower[String(v ?? '').trim().toLowerCase()];
    if (!k) throw new Error(`Unknown ${what}: ${v} (use ${keys.join(' | ')})`);
    return k;
  };
};

// In cycle order (Alt+O steps through them).
export const COMPARE_MODES = Object.freeze(['none', 'original', 'vertical', 'horizontal']);

// One descriptor per simple setting: `field`, `parse` (undefined ABORTS), `mirror` DOM twins,
// `afterSet`, `redraw` (always, even on persist:false); save/remoteSync/filterDirty/history gated
// on `persist`, `history` meaning one undo step per commit that moves the filter (filterStep.js).
export const SETTINGS = Object.freeze({
  color: {
    field: 'color', parse: toStr,
    mirror: [{ id: 'line-color', kind: 'value' }],
    save: true,
  },
  // Redraws: the in-progress point preview follows this default live.
  pointColor: {
    field: 'pointColor', parse: toStr,
    mirror: [{ id: 'point-color', kind: 'value' }],
    redraw: true, save: true,
  },
  thickness: {
    field: 'thickness', parse: clamped(storedSize),
    mirror: [{ id: 'line-thickness', kind: 'value' }, { id: 'ctx-thickness', kind: 'valueSkipFocus' }],
    redraw: true, save: true,
  },
  pointSize: {
    field: 'pointSize', parse: clamped(storedSize),
    mirror: [{ id: 'point-size', kind: 'value' }, { id: 'ctx-point-size', kind: 'valueSkipFocus' }],
    redraw: true, save: true,
  },
  filterColor: {
    field: 'filterColor', parse: toStr,
    mirror: [{ id: 'filter-color', kind: 'value' }, { id: 'ctx-tint-color', kind: 'value' }],
    redraw: true, save: true, remoteSync: true, filterDirty: true, history: true,
  },
  showPoints: {
    field: 'showPoints', parse: b => !!b,
    mirror: [{ id: 'show-points', kind: 'checked' }, { id: 'ctx-chk-points', kind: 'checkIcon' }],
    redraw: true, save: true,
  },
  showLines: {
    field: 'showLines', parse: b => !!b,
    mirror: [{ id: 'show-lines', kind: 'checked' }, { id: 'ctx-chk-lines', kind: 'checkIcon' }],
    redraw: true, save: true,
  },
  style: {
    field: 'style', parse: toStr,
    mirror: [{ id: 'line-style', kind: 'value' }, { id: 'ctxLineStyle', kind: 'radio' }],
    save: true,
  },
  imageFilter: {
    field: 'imageFilter', parse: toStr,
    mirror: [{ id: 'image-filter', kind: 'value' }, { id: 'ctxFilter', kind: 'radio' }],
    afterSet: (self) => {
      const app = self.app;
      paintTintControls(app.imageFilter === 'custom');
    },
    redraw: true, save: true, remoteSync: true, filterDirty: true, history: true,
  },
  compareMode: {
    field: 'compareMode',
    parse: v => {
      const s = String(v);
      if (!COMPARE_MODES.includes(s))
        throw new Error(`Unknown compare mode: ${v} (use ${COMPARE_MODES.join(' | ')})`);
      return s;
    },
    mirror: [{ id: 'compare-mode', kind: 'value' }],
    // Compare is read-only: grey out the editing toolbar controls.
    afterSet: (self) => changed(self.app, CHANGE.compare),
    redraw: true,
  },
  pageSize: {
    field: 'pageSize',
    parse: v => {
      const n = normalizePageSize(v);
      if (!n) throw new Error(`Unknown page size: ${v} (use a named ISO format (A0–C10) or 'custom')`);
      return n;
    },
    mirror: [{ id: 'page-size', kind: 'value' }],
    afterSet: (self) => {
      const app = self.app;
      paintCustomSizeGroup(app.pageSize === 'custom');
      app.coordTable.update();
    },
    redraw: true, save: true, remoteSync: true,
  },
  // How the pixels map onto the page (constants.json PAGE_FIT); the canvas itself never stretches.
  pageFit: {
    field: 'pageFit', parse: tableKey(PAGE_FIT_MODES, 'page fit'),
    mirror: [{ id: 'page-fit', kind: 'value' }],
    afterSet: (self, v, { prev, persist }) => {
      paintPageFitControls(self.app.pageFit);
      if (persist) self.app.imageModel?.followPageFit(prev);
      self.app.coordTable.update();
    },
    redraw: true, save: true, remoteSync: true,
  },
  // Where a Place fit sets the image on its page.
  pageAnchor: {
    field: 'pageAnchor', parse: tableKey(PAGE_ANCHORS, 'page anchor'),
    mirror: [{ id: 'page-anchor', kind: 'value' }],
    afterSet: (self) => self.app.coordTable.update(),
    redraw: true, save: true, remoteSync: true,
  },
  // Stored in cm but shown in the active display unit, so the mirror is a converted value.
  customPageWidth: {
    field: 'customPageWidth', parse: toNum,
    afterSet: (self) => {
      const app = self.app;
      setVal('custom-page-width', cmToUnit(app.customPageWidth, app.unit));
      app.coordTable.update();
    },
    redraw: true, save: true, remoteSync: true,
  },
  customPageHeight: {
    field: 'customPageHeight', parse: toNum,
    afterSet: (self) => {
      const app = self.app;
      setVal('custom-page-height', cmToUnit(app.customPageHeight, app.unit));
      app.coordTable.update();
    },
    redraw: true, save: true, remoteSync: true,
  },
  unit: {
    field: 'unit', parse: u => (u === 'in' || u === 'mm' ? u : 'cm'),
    mirror: [{ id: 'unit-select', kind: 'value' }],
    afterSet: (self) => {
      const app = self.app;
      app.applyUnitToUI();
      app.coordTable.update();
      app.updateCoordStatus();
    },
    redraw: true, save: true,
  },
  allowFormulas: {
    field: 'allowFormulas', parse: b => !!b,
    mirror: [{ id: 'allow-formulas', kind: 'checked' }],
    // The expressions are KEPT so re-enabling restores them.
    afterSet: (self) => {
      const app = self.app;
      self.syncFormulaUI(app.allowFormulas);
      if (!app.allowFormulas) self.showFormulaError(false);
      self.refreshFormulaCoords();
    },
    save: true, remoteSync: true,
  },
});
