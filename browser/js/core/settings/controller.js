import { setVal } from '../../utils.js';
import { COMMIT_DEBOUNCE_MS } from '../../ui/control/numericInput.js';
import { MOTION_MODES, checkedDrawingStyle, setMotionPrefs, motionPrefs } from '../../ui/motion/motionPrefs.js';
import { NOTIFY_CHANNELS, setNotifyChannel } from './notifyChannel.js';
import {
  applyMirror, paintFormulaToggle, paintFormulaError,
  readControl, forEachControl, paintTooltipOption, paintMotionMode, paintMotionDrawing,
  paintMotionMultiWindow, paintHoverPreview, paintNotifyChannel,
} from '../../ui/settings/settingMirrors.js';
import { SETTINGS } from './registry.js';
import { FilterSteps } from './filterStep.js';
import { formulaContext } from '../parse/pageMetrics.js';
import { viewerRefuses } from '../app/viewerLock.js';
import { shareDrawing } from './tabLook.js';

export { COMPARE_MODES } from './registry.js';
// The on/off motion prefs, each with the Visuals checkbox it repaints.
const MOTION_SWITCHES = { drawing: [checkedDrawingStyle, paintMotionDrawing], multiWindow: [(v) => !!v, paintMotionMultiWindow], hoverPreview: [(v) => !!v, paintHoverPreview] };

// `persist:false` is the live-drag (input) path that commits on the trailing change.
export class SettingsController {
  constructor(app) {
    this.app = app;
    this.filterSteps = new FilterSteps(app);
  }

  // Registry-driven setter: write the model field, mirror every bound element, then the
  // declared commit (redraw always; save / remoteSync / filterDirty / history only when persisting).
  set(key, value, { persist = true } = {}) {
    const d = SETTINGS[key];
    if (!d) throw new Error(`Unknown setting: ${key}`);
    const app = this.app;
    // What the shared project carries is the host's to set: the controls snap back to it.
    if (d.remoteSync && viewerRefuses(app)) { for (const m of d.mirror || []) applyMirror(m, app[d.field]); return; }
    const v = d.parse ? d.parse(value) : value;
    if (v === undefined) return;
    const prev = app[d.field];
    app[d.field] = v;
    for (const m of d.mirror || []) applyMirror(m, v);
    if (d.afterSet) d.afterSet(this, v, { prev, persist });
    if (d.redraw) app.renderer.redraw();
    if (persist) {
      if (d.filterDirty) app.filterDirty = true;
      if (d.save) { app.storage.saveSoon(); shareDrawing(app, d.field); }
      if (d.remoteSync) app.remoteSync.scheduleRemoteSync();
      if (d.history) this.filterSteps.committed();
    }
  }

  // A new line colour never recolours points still following it ('' pointColor): they keep theirs.
  setColor(v, opts) {
    if (!this.app.pointColor && this.app.color) this.set('pointColor', this.app.color, { persist: false });
    this.set('color', v, opts);
  }
  setPointColor(v, opts) { this.set('pointColor', v, opts); }

  setThickness(n, opts) { this.set('thickness', n, opts); }
  setPointSize(n, opts) { this.set('pointSize', n, opts); }
  setLineStyle(s) { this.set('style', s); }
  setShowPoints(b) { this.set('showPoints', b); }
  setShowLines(b) { this.set('showLines', b); }
  setImageFilter(f) { this.set('imageFilter', f); }
  setCompareMode(m) { this.set('compareMode', m); }

  // Live-apply a setting's VISUAL effect without committing it (the dropdowns' hover
  // preview): model field + repaint, `shown` also on its controls. Restore by previewing the committed value.
  preview(key, value, { shown = false } = {}) {
    const d = SETTINGS[key];
    let v;
    try { v = d.parse ? d.parse(value) : value; } catch { return; }   // an unknown key (no d) lands here too
    if (v === undefined) return;
    this.app[d.field] = v;
    if (shown) for (const m of d.mirror || []) applyMirror(m, v);
    if (d.redraw) this.app.renderer.redraw();
  }

  // 0..1, clamped so a sliver of each side stays visible. Transient view state — redraw only;
  // a drag's burst of moves paints once per frame.
  setCompareSplit(v, { dragging = false } = {}) {
    const n = parseFloat(v);
    if (Number.isNaN(n)) return;
    this.app.compareSplit = Math.min(0.98, Math.max(0.02, n));
    if (dragging) this.app.renderer.requestRedraw();
    else this.app.renderer.redraw();
  }

  setFilterColor(v, opts) { this.set('filterColor', v, opts); }

  // Mode and tint as one commit, and one undo step; either may be left out.
  setFilter({ filter, filterColor } = {}, opts) {
    this.filterStep(() => {
      if (filterColor != null) this.set('filterColor', filterColor);
      if (filter != null) this.set('imageFilter', filter);
    }, opts);
  }

  filterStep(fn, opts) { return this.filterSteps.batch(fn, opts); }
  setPageSize(size) { this.set('pageSize', size); }

  // Stored in cm (the model unit); the UI handler converts the typed value first.
  setCustomPageWidth(cm) { this.set('customPageWidth', cm); }
  setCustomPageHeight(cm) { this.set('customPageHeight', cm); }
  setUnit(u) { this.set('unit', u); }

  syncFormulaUI(checked) { paintFormulaToggle(checked); }
  showFormulaError(hasError) { paintFormulaError(hasError); }

  refreshFormulaCoords() {
    const app = this.app;
    const li = app.coordLineIdx;
    const pts = li === -1
      ? (app.currentLine ? app.currentLine.points : null)
      : (app.lines[li] ? app.lines[li].points : null);
    app.coordTable.update(pts, li);
  }

  setAllowFormulas(b) { this.set('allowFormulas', b); }

  // A formula applies when typing SETTLES, on the numeric fields' delay (js/ui/control/numericInput.js);
  // the pair being typed is never written back, so the caret stays put.
  wireFormulaInputs({ x, y, mirrorX, mirrorY }) {
    const app = this.app;
    const read = (id) => readControl(id);
    const ctx = () => formulaContext(app);
    const bothValid = () => app.formula.validateCtx(read(x), ctx()) && app.formula.validateCtx(read(y), ctx());
    let timer = null;

    const commit = () => {
      clearTimeout(timer);
      timer = null;
      const fx = read(x);
      const fy = read(y);
      // Settled and still unparseable → flag it; the last good transform stays in force.
      if (!bothValid()) { this.showFormulaError(true); return; }
      this.showFormulaError(false);
      if ((fx === app.formulaX && fy === app.formulaY) || viewerRefuses(app)) return;
      app.formulaX = fx;
      app.formulaY = fy;
      setVal(mirrorX, fx);
      setVal(mirrorY, fy);
      this.refreshFormulaCoords();
      app.storage.saveSoon();
      app.remoteSync.scheduleRemoteSync();
    };

    forEachControl([x, y], (el) => {
      el.addEventListener('input', () => {
        clearTimeout(timer);
        // A stale error clears as soon as the text is valid; a wrong one is only flagged on settle.
        if (bothValid()) this.showFormulaError(false);
        timer = setTimeout(commit, COMMIT_DEBOUNCE_MS);
      });
      el.addEventListener('blur', () => commit());
      el.addEventListener('keydown', (e) => { if (e.key === 'Enter' && !e.isComposing) { e.preventDefault(); commit(); } });
    });
    return commit;
  }

  // Throws on an invalid expression so the console surfaces it (the UI handler shows the inline error).
  setFormula(axis, expr) {
    const app = this.app;
    const a = axis === 'y' ? 'y' : 'x';
    const v = String(expr ?? '').trim();
    if (v && !app.formula.validateCtx(v, formulaContext(app))) throw new Error(`Invalid ${a} formula: ${expr}`);
    if (viewerRefuses(app)) return;
    if (a === 'x') app.formulaX = v; else app.formulaY = v;
    setVal(`formula-${a}`, v);
    setVal(`ctx-formula-${a}`, v);
    this.showFormulaError(false);
    this.refreshFormulaCoords();
    app.storage.saveSoon();
    app.remoteSync.scheduleRemoteSync();
  }

  // key ∈ 'enabled' | 'page' | 'screen' | 'coords'.
  setTooltipOption(key, on) {
    const app = this.app;
    const propMap = { enabled: 'tooltipEnabled', page: 'tooltipShowPage', screen: 'tooltipShowScreen', coords: 'tooltipShowCoords' };
    const idMap = { enabled: 'ctx-tt-enabled', page: 'ctx-tt-page', screen: 'ctx-tt-screen', coords: 'ctx-tt-coords' };
    const prop = propMap[key];
    if (!prop) throw new Error(`Unknown tooltip option: ${key}`);
    app[prop] = !!on;
    paintTooltipOption(idMap[key], on);
    app.storage.saveSoon();
    try { app.tooltip?.refresh?.(); } catch { /* tooltip not mounted */ }
  }

  // Motion is app-wide, not part of the project: the shared store, and still the one funnel
  // the visuals modal and the console facade both come through.
  setMotion(key, value) {
    if (key === 'mode') {
      const m = String(value).trim().toLowerCase();
      if (!MOTION_MODES.includes(m))
        throw new Error(`Unknown motion mode: ${value} (use ${MOTION_MODES.join(' | ')})`);
      setMotionPrefs({ mode: m });
      paintMotionMode(m);
    } else if (Object.hasOwn(MOTION_SWITCHES, key)) {
      const [read, paint] = MOTION_SWITCHES[key];
      paint(setMotionPrefs({ [key]: read(value) })[key]);
    } else if (key === 'speed' || key === 'consoleSpeed') {
      setMotionPrefs({ [key]: value });   // clamped as it is stored
    } else {
      throw new Error(`Unknown motion setting: ${key} (use mode | drawing | multiWindow | hoverPreview | speed | consoleSpeed)`);
    }
    return motionPrefs();
  }

  // Where a notice shows, app-wide like motion: the one funnel for the modal and the facade.
  setNotifyChannel(value) {
    const c = String(value).trim().toLowerCase();
    if (!NOTIFY_CHANNELS.includes(c))
      throw new Error(`Unknown notification channel: ${value} (use ${NOTIFY_CHANNELS.join(' | ')})`);
    setNotifyChannel(c);
    paintNotifyChannel(c);
    return c;
  }

  // key ∈ 'fill' | 'selGlow' | 'hoverRing' | 'focusRing'; `persist:false` is a well's live drag.
  setVisualColor(key, value, { persist = true } = {}) {
    const app = this.app;
    const propMap = { fill: 'defaultFillColor', selGlow: 'selGlowColor', hoverRing: 'hoverRingColor', focusRing: 'focusRingColor' };
    const idMap = { fill: 'vs-fill', selGlow: 'vs-sel-glow', hoverRing: 'vs-hover-ring', focusRing: 'vs-focus-ring' };
    const prop = propMap[key];
    if (!prop) throw new Error(`Unknown visual color: ${key}`);
    app[prop] = String(value);
    setVal(idMap[key], app[prop]);
    app.renderer.redraw();
    if (persist) { app.storage.saveSoon(); shareDrawing(app, prop); }
  }
}
