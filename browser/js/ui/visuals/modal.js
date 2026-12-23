import { StencilElement, hostTag, define, wireModalShell, attachSearchFilter, rowMatches } from '../base.js';
import { visualsModalInner } from './markup.js';
import { setVal, setRadioGroup, notify } from '../../utils.js';
import { defaultAccent, defaultThemeMode } from '../skin/defaults.js';
import { buildAccentPicker } from '../accent/picker.js';
import { motionModeIcon } from '../motion/icons.js';
import { enhanceSelect } from '../control/customSelect.js';
import { motionPrefs, motionOverridden, MOTION_EVENT } from '../motion/motionPrefs.js';
import { subscribe, EVENTS } from '../../eventBus/appBus.js';
import { wireSpeedRow, wireVoiceSilenceRow, wireToolbarLookRow } from './rows.js';
import { wireNotifyRow } from './notifyRow.js';
import { wirePairRow } from './pairRow.js';
import { wireLookSyncRow } from './lookSyncRow.js';
import { shareDrawing, onLookSync } from '../../core/settings/tabLook.js';
import { wireFsRevealRow } from './fsRevealRow.js';
import { clampThickness, clampPointSize } from '../../core/settings/limits.js';
import { resetAsk, motionDefaults, atDefaults, wireResetState } from './resetAll.js';
import constants from '../../../../common/config/constants.json' with { type: 'json' };
// ── Component: visual defaults modal ────────────────────────────
export class StencilVisualsModal extends StencilElement {
  static inner() { return visualsModalInner(); }
  static template() { return hostTag('stencil-visuals-modal', 'id="visuals-modal-overlay" class="app-modal-overlay"', StencilVisualsModal.inner()); }

  wire(app) {
    const overlay = document.getElementById('visuals-modal-overlay');
    const openBtn = document.getElementById('visuals-btn');
    const closeBtn = document.getElementById('visuals-close');
    const resetBtn = document.getElementById('vs-reset');
    const search = document.getElementById('vs-search');
    const bodyEl = overlay.querySelector('.settings-body');

    // Filter rows by their label; hide section headers whose rows all hid.
    const emptyMsg = document.createElement('div');
    emptyMsg.className = 'info-empty';
    emptyMsg.textContent = 'No matching settings.';
    emptyMsg.style.display = 'none';
    bodyEl.appendChild(emptyMsg);
    const applyFilter = () => {
      const q = search.value || '';
      let any = false, section = null, sectionMatch = false;
      const flush = () => { if (section) section.style.display = sectionMatch ? '' : 'none'; };
      for (const el of bodyEl.children) {
        if (el.classList.contains('vs-section')) { flush(); section = el; sectionMatch = false; }
        else if (el.classList.contains('vs-row')) {
          const label = el.querySelector('label')?.textContent || '';
          const match = rowMatches(label, q);
          el.style.display = match ? '' : 'none';
          if (match) { sectionMatch = true; any = true; }
        }
      }
      flush();
      emptyMsg.style.display = any ? 'none' : '';
    };
    attachSearchFilter(search, applyFilter);

    const VIS_DEFAULTS = { ...constants.DEFAULT_VISUALS, holdDrawDelay: constants.HOLD_DRAW.delayMs };
    const ownRows = [wireVoiceSilenceRow(), wireNotifyRow(app), wireFsRevealRow(overlay), wirePairRow(overlay), wireToolbarLookRow(overlay), wireLookSyncRow(overlay, app)];   // each fills and resets itself
    const syncReset = wireResetState(overlay, resetBtn, () => atDefaults(app, VIS_DEFAULTS, ownRows));

    // Main theme — a custom colour-swatch dropdown (./picker.js).
    const accentMount = document.getElementById('vs-accent');
    const accentPicker = buildAccentPicker(accentMount, {
      current: app.customAccent || app.accent,
      // A #hex value means a custom colour → setCustomAccent; a preset key → setAccent. The picker is
      // the swap origin, so the palette floods out of the control under the cursor.
      onSelect: (key) => {
        const from = accentMount.querySelector('.accent-dd-trigger') || accentMount;
        return /^#/.test(key) ? app.accents.setCustomAccent(key, from) : app.accents.setAccent(key, from);
      },
      // Resting on a preset row previews it on the page; leaving or closing without a pick floods
      // back to the committed accent (accentController).
      preview: {
        on: (key) => app.accents.previewAccent?.(key, accentMount.querySelector('.accent-dd-trigger') || accentMount),
        off: () => app.accents.endAccentPreview?.(accentMount.querySelector('.accent-dd-trigger') || accentMount),
      },
    });
    // Its row's title resets it like any other row's (ui/control/reset/dblReset.js), from the picker.
    accentMount.closest('.vs-row')?.querySelector('label')?.addEventListener('dblclick', () =>
      app.accents.setAccent(defaultAccent(), accentMount.querySelector('.accent-dd-trigger') || accentMount));
    // The accent moved elsewhere (another tab) — keep this picker in sync; custom hex first.
    subscribe(EVENTS.accentChanged,
      (e) => accentPicker.set(typeof e.detail === 'string' ? e.detail : (app.customAccent || app.accent)));

    // Appearance — light, dark, or SYSTEM (the toolbar moon/sun is the quick flip); the
    // select is the swap origin, so the palette floods out of the touched control.
    const appearance = document.getElementById('vs-appearance');
    // Our own list, not the OS's — a native <select> popup is drawn by the platform and
    // ignores the app's theme entirely (ui/control/customSelect.js).
    enhanceSelect(appearance);
    const syncAppearance = () => { appearance.value = app.accents.themeMode; };
    syncAppearance();
    appearance.addEventListener('change', () => {
      const from = appearance.closest('.accent-dd')?.querySelector('.accent-dd-trigger') || appearance;
      app.accents.setThemeMode(appearance.value, from);
    });
    // The toolbar toggle (or another tab) can move it while this dialog is open.
    subscribe(EVENTS.themeChanged, syncAppearance);

    // ── Motion: the stroke animation, side-by-side windows, and the interface, all
    // app-wide (ui/motion/motionPrefs.js), routed through the shared setter the console uses. ──
    const [motionMode, drawing, speed, speedValue, cSpeed, cSpeedValue] = ['vs-motion-mode', 'vs-draw-anim', 'vs-motion-speed', 'vs-motion-speed-value', 'vs-console-speed', 'vs-console-speed-value'].map((id) => document.getElementById(id));
    const speedRow = wireSpeedRow({ range: speed, number: speedValue, key: 'speed', app });
    const consoleRow = wireSpeedRow({ range: cSpeed, number: cSpeedValue, key: 'consoleSpeed', app });
    // Enhanced HERE, with each mode's glyph (animated on hover), not by the app-wide pass
    // — data-cs-skip on the <select> keeps that pass off it, or its plain rows would win.
    for (const select of [motionMode, drawing]) enhanceSelect(select, { icons: motionModeIcon });
    const checks = [['vs-multi-window', 'multiWindow'], ['vs-hover-preview', 'hoverPreview']].map(([id, k]) => [document.getElementById(id), k]);
    const syncMotion = () => {
      const m = motionPrefs();
      for (const [box, key] of checks) box.checked = m[key];
      [motionMode.value, drawing.value] = [m.mode, m.drawing];
      speedRow.paint(m.speed);
      consoleRow.paint(m.consoleSpeed);
    };
    syncMotion();
    for (const [box, key] of checks) box.addEventListener('change', () => app.settings.setMotion(key, box.checked));
    for (const [select, key] of [[motionMode, 'mode'], [drawing, 'drawing']]) select.addEventListener('change', () => app.settings.setMotion(key, select.value));
    // Moved from the console (or another dialog) while this one is open.
    subscribe(MOTION_EVENT, syncMotion);

    const els = {
      lineColor: document.getElementById('vs-line-color'),
      thickness: document.getElementById('vs-thickness'),
      point: document.getElementById('vs-point'),
      style: document.getElementById('vs-style'),
      fill: document.getElementById('vs-fill'),
      selGlow: document.getElementById('vs-sel-glow'),
      hoverRing: document.getElementById('vs-hover-ring'),
      focusRing: document.getElementById('vs-focus-ring'),
      holdDelay: document.getElementById('vs-hold-delay')
    };

    // The colour wells read their hex beside the chip (desktop parity), kept in step.
    const syncHex = (input) => {
      const hex = input.parentElement?.querySelector('.vs-hex');
      if (hex) hex.textContent = String(input.value || '').toUpperCase();
    };
    const wells = [els.lineColor, els.fill, els.selGlow, els.hoverRing, els.focusRing];
    wells.forEach(w => w.addEventListener('input', () => syncHex(w)));

    // Line style takes the same themed dropdown as Appearance.
    enhanceSelect(els.style);

    const populate = () => {
      syncMotion();
      accentPicker.set(app.customAccent || app.accent);
      els.lineColor.value = app.color;
      els.thickness.value = app.thickness;
      els.point.value = app.pointSize;
      els.style.value = app.style;
      els.holdDelay.value = app.holdDrawDelay ?? VIS_DEFAULTS.holdDrawDelay;
      for (const row of ownRows) row.populate();
      els.fill.value = app.defaultFillColor || VIS_DEFAULTS.defaultFillColor;
      els.selGlow.value = app.selGlowColor   || VIS_DEFAULTS.selGlowColor;
      els.hoverRing.value = app.hoverRingColor || VIS_DEFAULTS.hoverRingColor;
      els.focusRing.value = app.focusRingColor || VIS_DEFAULTS.focusRingColor;
      wells.forEach(syncHex);
    };

    // Default-line controls mirror the main toolbar inputs
    els.lineColor.addEventListener('input', e => {
      app.color = e.target.value;
      setVal('line-color', e.target.value);
    });
    els.lineColor.addEventListener('change', () => { app.storage.saveSoon(); shareDrawing(app, 'color'); });
    els.thickness.addEventListener('change', e => {
      app.thickness = clampThickness(parseInt(e.target.value, 10) || app.thickness);
      e.target.value = app.thickness;
      setVal('line-thickness', app.thickness);
      app.storage.saveSoon(); shareDrawing(app, 'thickness');
    });
    els.point.addEventListener('change', e => {
      app.pointSize = clampPointSize(parseInt(e.target.value, 10) || app.pointSize);
      e.target.value = app.pointSize;
      setVal('point-size', app.pointSize);
      app.renderer.redraw(); app.storage.saveSoon(); shareDrawing(app, 'pointSize');
    });
    els.style.addEventListener('change', e => {
      app.style = e.target.value;
      setVal('line-style', e.target.value);
      setRadioGroup('ctxLineStyle', e.target.value);
      app.storage.saveSoon(); shareDrawing(app, 'style');
    });
    els.holdDelay.addEventListener('change', e => {
      app.input.setHoldDrawDelay(e.target.value);
      e.target.value = app.holdDrawDelay; // reflect the clamped value
    });
    // Shared core setter (also used by the console: stencil.settings.fillColor, etc.)
    for (const [key, el] of [['fill', els.fill], ['selGlow', els.selGlow], ['hoverRing', els.hoverRing], ['focusRing', els.focusRing]]) {
      el.addEventListener('input', e => app.settings.setVisualColor(key, e.target.value, { persist: false }));
      el.addEventListener('change', e => app.settings.setVisualColor(key, e.target.value));
    }

    // Only what is off its default is set: the same accent flooded the page again, the same motion mode re-announced.
    const resetAll = () => {
      Object.assign(app, VIS_DEFAULTS);
      if (app.customAccent || app.accent !== defaultAccent()) app.accents.setAccent(defaultAccent());
      if (app.accents.themeMode !== defaultThemeMode()) app.accents.setThemeMode(defaultThemeMode(), resetBtn);
      const held = motionPrefs();
      for (const [k, v] of motionDefaults()) if (motionOverridden() || held[k] !== v) app.settings.setMotion(k, v);
      for (const row of ownRows) row.reset();
      setVal('line-color', app.color); setVal('line-thickness', app.thickness);
      setVal('point-size', app.pointSize); setVal('line-style', app.style);
      populate();
      app.renderer.redraw(); app.storage.saveSoon(); shareDrawing(app, ...Object.keys(VIS_DEFAULTS)); syncReset();
    };
    resetBtn.addEventListener('click', async () => {
      const [ask, resetOnce] = resetAsk(resetAll);
      if (await app.confirm(...ask)) { resetOnce(); notify('Visual defaults reset', 'ok'); }
    });

    onLookSync(() => { populate(); syncReset(); });   // the switch, or another tab's look, moved the rows
    wireModalShell(overlay, openBtn, closeBtn, {
      onOpen: () => { populate(); search.value = ''; applyFilter(); syncReset(); },
      focusOnOpen: search,
    });
  }
}
define('stencil-visuals-modal', StencilVisualsModal);
