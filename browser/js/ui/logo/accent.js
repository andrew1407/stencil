import { ACCENTS, accentHex, normalizeHex } from '../../core/settings/accents.js';
import { defaultAccent } from '../skin/defaults.js';
import { wireLogoAccentMenu } from './accentMenu.js';
import { colorTrial } from '../bindings/controls/colorTrial.js';

// Double-click (or double-tap) the logo opens a native colour picker that tints this page's
// accent only — not saved, not synced; a Visuals preset clears it. Exported for tests.
export function wireLogoColorPicker(logo, app) {
  if (!logo || !app) return;
  logo.style.cursor = 'pointer';
  const wrap = logo.closest?.('.app-logo-wrap') || logo;

// Hover latch: the pulse/ray loop (animations/icon/hover.css) keys on .logo-hover, not :hover —
// the browser drops page hover for the whole accent/theme view transition.
  const setHover = (on) => wrap.classList?.toggle('logo-hover', on);
  wrap.addEventListener('pointerenter', () => setHover(true));
  wrap.addEventListener('pointerleave', () => {
    const root = document.documentElement;
    // Animation state only — the menu's peek lifetime is the gesture machine's business.
    if (!root.classList?.contains('theme-instant')) { setHover(false); return; }
    const settle = () => {
      if (root.classList.contains('theme-instant')) { setTimeout(settle, 60); return; }
      setTimeout(() => { if (!wrap.matches(':hover')) setHover(false); }, 90);
    };
    settle();
  });

  const { menuShowing, closeMenu, altPeek, menuKind } = wireLogoAccentMenu(logo, wrap, app);

// Single-click cycles the preset (a custom colour resets to the default, the skin's under one), deferred so a
// double-click cancels it; the logo is the swap origin (desktop: MainWindow.cpp too).
  const cycleAccent = () => {
    if (app.customAccent) { app.accents.setAccent(defaultAccent(logo.ownerDocument), logo); return; }
    const keys = ACCENTS.map((a) => a.key);
    const i = keys.indexOf(app.accent);
    app.accents.setAccent(keys[(i + 1) % keys.length], logo);
  };
  let clickTimer = null;
  logo.addEventListener('click', (e) => {
// Alt+click opens the menu as a peek instead of cycling; an Alt-opened menu treats the
// click as part of the hold, a sticky one toggles closed.
    if (e.altKey) {
      if (clickTimer) { clearTimeout(clickTimer); clickTimer = null; }
      if (menuShowing()) { if (menuKind() !== 'peek') closeMenu(); return; }
      altPeek();
      return;
    }
    if (clickTimer) return;   // second click of a dbl — let dblclick handle it
    clickTimer = setTimeout(() => { clickTimer = null; cycleAccent(); }, 220);
  });

// Kept in normal flow (not display:none / zero-size) or the browser won't open its picker.
  const picker = document.createElement('input');
  picker.type = 'color';
  picker.setAttribute('aria-hidden', 'true');
  picker.tabIndex = -1;
  picker.style.cssText = 'position:absolute;width:1px;height:1px;opacity:0;border:0;padding:0;pointer-events:none;';
  logo.insertAdjacentElement('afterend', picker);

// Same origin as the cycle: the native picker is an OS window, so there is no press to read.
  // Live while dragging, a paint at most every few frames; the release commits, and a picker
  // dismissed without one leaves the app's accent.
  const trial = colorTrial(picker, { onTry: (hex) => (hex ? app.accents.dragCustomAccent(hex) : app.accents.endCustomAccentDrag()),
    onCommit: (hex) => app.accents.setCustomAccent(hex, logo, { flood: false }) });
  const open = () => {
    const cur = app.customAccent || getComputedStyle(document.documentElement).getPropertyValue('--accent');
    picker.value = normalizeHex(cur) || accentHex(app.accent);
    trial(logo);
  };
  logo.addEventListener('dblclick', () => {
    if (clickTimer) { clearTimeout(clickTimer); clickTimer = null; }
    open();
  });
  logo.addEventListener('mousedown', (e) => { if (e.detail > 1) e.preventDefault(); });

  let lastTap = 0;
  logo.addEventListener('touchend', (e) => {
    const now = Date.now();
    if (now - lastTap < 400) {
      e.preventDefault();
      lastTap = 0;
      open();
    } else {
      lastTap = now;
    }
  });
}
