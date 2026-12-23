// ── window.stencil: the settings namespace ──────────────────────
// Extracted from stencilApi.js. A fresh accessor object per access (the setters close over
// the app); the same descriptors are also spread onto the facade itself, so
// `stencil.lineColor` and `stencil.settings.lineColor` are one setter.
import { ACCENTS, isAccent, normalizeHex, toHexColor } from '../core/settings/accents.js';
import { notifyChannel } from '../core/settings/notifyChannel.js';
import { loadVoiceSettings, saveVoiceSettings, isLanguageTag, clampSilenceMs, SILENCE_MS_MIN, SILENCE_MS_MAX } from '../llm/voice/settings.js';
import { validateHexColor } from '../core/parse/validation.js';
import { splitKeywords, str } from './coerce.js';
import { setDrawMode } from '../core/draw/mode.js';
import { cliModeGate, gateWrites, GATED_SETTINGS } from './shell/gate.js';
import { assertEditable } from '../core/app/viewerLock.js';

// What the shared project carries: a viewer guest's script sets none of it (pair contract §6b).
const PROJECT_SETTINGS = ['filter', 'filterColor', 'pageSize', 'pageWidth', 'pageHeight', 'pageFit', 'pageAnchor', 'allowFormulas', 'formulaX', 'formulaY',
  'projectColor', 'description', 'keywords'];

export const createSettingsFacade = ({ app, guard, ui = {} }) => {
  // ── Settings namespace (fresh object per access; setters close over app) ──
  const settingsAccessors = () => ({
    get lineColor() { return app.color; }, set lineColor(v) { app.settings.setColor(toHexColor(v)); },
    // Default point colour for NEW lines; '' (or null) means "follow lineColor".
    get pointColor() { return app.pointColor; },
    set pointColor(v) { app.settings.setPointColor(v == null || v === '' ? '' : toHexColor(v)); },
    get thickness() { return app.thickness; }, set thickness(v) { app.settings.setThickness(v); },
    get pointSize() { return app.pointSize; }, set pointSize(v) { app.settings.setPointSize(v); },
    get lineStyle() { return app.style; }, set lineStyle(v) { app.settings.setLineStyle(v); },
    get pointStyle() { return app.showPoints; }, set pointStyle(v) { app.settings.setShowPoints(v); },   // points visible?
    get showPoints() { return app.showPoints; }, set showPoints(v) { app.settings.setShowPoints(v); },
    get showLines() { return app.showLines; }, set showLines(v) { app.settings.setShowLines(v); },
    get filter() { return app.imageFilter; }, set filter(v) { app.settings.setImageFilter(v); },   // 'none'|'bw'|'sepia'|'invert'|'contour'|'custom'
    get compareMode() { return app.compareMode; }, set compareMode(v) { app.settings.setCompareMode(v); },   // 'none'|'original'|'vertical'|'horizontal' — hold original vs current edit
    get compareSplit() { return app.compareSplit; }, set compareSplit(v) { app.settings.setCompareSplit(v); },   // divider position 0..1 for the split modes
    get filterColor() { return app.filterColor; }, set filterColor(v) { app.settings.setFilterColor(toHexColor(v)); },
    get unit() { return app.unit; }, set unit(v) { app.settings.setUnit(v); },
    get pageSize() { return app.pageSize; }, set pageSize(v) { app.settings.setPageSize(v); },            // case-insensitive: any ISO name A0–C10 ('a3', 'b5', …) or 'custom'
    get pageWidth() { return app.customPageWidth; }, set pageWidth(v) { app.settings.setCustomPageWidth(Number(v)); },     // cm; applies when pageSize='custom'
    get pageHeight() { return app.customPageHeight; }, set pageHeight(v) { app.settings.setCustomPageHeight(Number(v)); },  // cm; applies when pageSize='custom'
    // How the pixels map onto the page (constants.json PAGE_FIT): 'crop' | 'fitPortrait' | 'fitLandscape' | 'placePortrait' | 'placeLandscape'.
    get pageFit() { return app.pageFit; }, set pageFit(v) { app.settings.set('pageFit', v); },
    get pageAnchor() { return app.pageAnchor; }, set pageAnchor(v) { app.settings.set('pageAnchor', v); },   // where a place* fit sets the image: 'center', 'topLeft', …
    get darkTheme() { return app.theme === 'dark'; }, set darkTheme(v) { app.accents.setTheme(v ? 'dark' : 'light'); },   // dark mode on/off
    // A preset key persists; a custom hex applies to this page only and is not saved. Either
    // reaches the other tabs while syncVisuals is on. Anything else throws.
    get mainTheme() { return app.customAccent || app.accent; },
    set mainTheme(v) {
      const s = str(v).trim();
      const k = s.toLowerCase();
      if (isAccent(k)) { app.accents.setAccent(k); return; }
      const hex = normalizeHex(s);
      if (hex) { app.accents.setCustomAccent(hex); return; }
      throw new Error(`Unknown theme "${v}". Use a hex like #ff5623, or one of: ${ACCENTS.map((a) => a.key).join(', ')}`);
    },
    get mainThemes() { return ACCENTS.map((a) => a.key); },                                       // available accent keys
    get projectColor() {
      const id = app.activeProjectId;
      return id != null ? (app.storage.store.getMeta(id)?.color || '') : '';
    },
    set projectColor(v) {
      const id = app.activeProjectId;
      if (id == null) throw new Error('No active project to color');
      const s = str(v).trim();
      if (!validateHexColor(s, { allowEmpty: true }).ok) throw new Error(`Invalid project color "${v}" — use a hex like #ff5623, or '' to clear`);
      app.projectTransfer.setProjectColor(id, s);
    },
    get description() {
      const id = app.activeProjectId;
      return id != null ? (app.storage.store.getMeta(id)?.description || '') : '';
    },
    set description(v) {
      const id = app.activeProjectId;
      if (id == null) throw new Error('No active project to describe');
      if (app.projectTransfer.setProjectDescription(id, str(v)) == null) throw new Error(`Could not set description on project ${id}`);
    },
    get keywords() {
      const id = app.activeProjectId;
      return id != null ? (app.storage.store.getMeta(id)?.keywords ?? []).slice() : [];
    },
    set keywords(v) {
      const id = app.activeProjectId;
      if (id == null) throw new Error('No active project to tag');
      if (app.projectTransfer.setProjectKeywords(id, splitKeywords(v)) == null) throw new Error(`Could not set keywords on project ${id}`);
    },
    get drawMode() { return app.drawMode; }, set drawMode(v) { setDrawMode(app, String(v).toLowerCase() === 'rect' ? 'rect' : 'line'); },
    // Hold-to-draw hold/dwell delay in milliseconds (clamped 100–3000). See holdDraw.js.
    get holdDrawDelay() { return app.holdDrawDelay; }, set holdDrawDelay(v) { app.input.setHoldDrawDelay(v); },
    get allowFormulas() { return app.allowFormulas; }, set allowFormulas(v) { app.settings.setAllowFormulas(v); },
    get formulaX() { return app.formulaX; }, set formulaX(v) { app.settings.setFormula('x', v); },
    get formulaY() { return app.formulaY; }, set formulaY(v) { app.settings.setFormula('y', v); },
    get drawingAnimations() { return ui.motionPrefs().drawing; },
    set drawingAnimations(v) { app.settings.setMotion('drawing', typeof v === 'string' ? v : !!v); },
    get drawingStyles() { return ui.DRAWING_STYLES.slice(); },
    get motionMode() { return ui.motionPrefs().mode; },
    set motionMode(v) { app.settings.setMotion('mode', v); },
    get motionModes() { return ui.MOTION_MODES.slice(); },
    // Many windows open at once, no dim or blur behind them, no outside-click close; off, one window at
    // a time over a dimmed, blurred page (support/motionPrefs.hpp multiWindow()).
    get multiWindow() { return ui.motionPrefs().multiWindow; },
    set multiWindow(v) { app.settings.setMotion('multiWindow', !!v); },
    // The interface's animation speed, clamped 0.1–1 (motion.json speed); the default 0.37 is the tuned pace.
    get motionSpeed() { return ui.motionPrefs().speed; },
    set motionSpeed(v) { app.settings.setMotion('speed', v); },
    // How fast the console reveals new output, clamped 0.01–1 (motion.json consoleSpeed); 1 shows it at once.
    get consoleSpeed() { return ui.motionPrefs().consoleSpeed; }, set consoleSpeed(v) { app.settings.setMotion('consoleSpeed', v); },
    get syncVisuals() { return ui.lookSynced(); }, set syncVisuals(v) { ui.setLookSync(app, !!v); },   // one look in every tab; off, the default, each its own
    // Where a notice shows: 'toast' (in the app) | 'system' (the browser's own, once granted).
    get notifyChannel() { return notifyChannel(); },
    set notifyChannel(v) { app.settings.setNotifyChannel(v); },
    get fillColor() { return app.defaultFillColor; }, set fillColor(v) { app.settings.setVisualColor('fill', toHexColor(v)); },
    get selectionGlow() { return app.selGlowColor; }, set selectionGlow(v) { app.settings.setVisualColor('selGlow', toHexColor(v)); },
    get hoverRing() { return app.hoverRingColor; }, set hoverRing(v) { app.settings.setVisualColor('hoverRing', toHexColor(v)); },
    get focusRing() { return app.focusRingColor; }, set focusRing(v) { app.settings.setVisualColor('focusRing', toHexColor(v)); },
    // Language: 'default' (English) or any BCP-47 tag; a live recognizer switches at once.
    // Silence: the pause that sends, clamped 500–10000 ms (js/llm/settings.js).
    get voiceInputLanguage() { return loadVoiceSettings().language; },
    set voiceInputLanguage(v) {
      const lang = str(v).trim();
      const isDefault = lang === '' || lang.toLowerCase() === 'default';
      if (!isDefault && !isLanguageTag(lang)) throw new Error(`Invalid voice input language "${v}" — use 'default' or a BCP-47 tag like en-US`);
      saveVoiceSettings({ ...loadVoiceSettings(), language: isDefault ? 'default' : lang });
    },
    get voiceSilenceMs() { return loadVoiceSettings().silenceMs; },
    set voiceSilenceMs(v) {
      if (!Number.isFinite(Number(v))) throw new Error(`Invalid voice silence "${v}" — milliseconds between ${SILENCE_MS_MIN} and ${SILENCE_MS_MAX}`);
      saveVoiceSettings({ ...loadVoiceSettings(), silenceMs: clampSilenceMs(v) });
    },
  });
  // The look and animation settings refuse while CLI mode covers the page (shell/gate.js).
  const gated = (obj) => gateWrites(gateWrites(obj, GATED_SETTINGS, (key) => cliModeGate(`the ${key} setting`)),
    PROJECT_SETTINGS, () => assertEditable(app));
  const settings = () => guard(gated(settingsAccessors()));
  return { settingsAccessors: () => gated(settingsAccessors()), settings };
};
