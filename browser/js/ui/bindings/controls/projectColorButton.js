import { SURFACE_MENU_IN_MS, SURFACE_MENU_OUT_MS } from '../../motion/surface/motion.js';
import { popupIn, popupOut } from '../../motion/control/popup.js';
import { rectCenter } from '../../motion/control/tips.js';
import { icon } from '../../icons.js';
import { normalizeHex } from '../../../core/settings/accents.js';
import { previewProjectColor } from '../../projects/window/projectTitle.js';
import { colorTrial } from './colorTrial.js';
import { registerColorSwatch } from '../../drag/colorDragSwatches.js';
import { wireColorButton } from '../../control/reset/dblReset.js';
// The neutral grey an uncoloured project name is painted in, not the theme accent.
const UNSET_NAME_COLOR = '#80868f';
// A colour dropped on the button lands as the picker's own commit; hovered by one, the project name wears it.
const registerNameDrop = (app, colorBtn, colorInput, nameColor) => registerColorSwatch(colorBtn, {
  read: nameColor,
  enabled: () => app.activeProjectId != null && !app.storage.incognito,
  apply: (value) => { colorInput.value = value; colorInput.dispatchEvent(new Event('change')); },
  hover: (value) => ({ face: () => { previewProjectColor(app, normalizeHex(value)); return () => previewProjectColor(app, null); } }),
});
export function wireProjectColorButton(app) {
  // A native picker for the colour of the project NAME: a drag tries colours on the name alone, closing
  // on one stores and pushes it once; a right-click or a double-click clears it to the theme accent.
  const colorBtn = document.getElementById('project-color-btn');
  const colorInput = document.getElementById('project-color-input');
  if (colorBtn && colorInput) {
    const openTrial = colorTrial(colorInput, {
      onTry: (value) => previewProjectColor(app, value && normalizeHex(value)),
      onCommit: (value) => {
        previewProjectColor(app, null);
        if (app.activeProjectId != null) app.projectTransfer.setProjectColor(app.activeProjectId, value);
      },
    });
    const nameColor = () => normalizeHex(app.storage.store.getMeta(app.activeProjectId)?.color || '') || UNSET_NAME_COLOR;
    registerNameDrop(app, colorBtn, colorInput, nameColor);
    const openPicker = () => {
      previewProjectColor(app, null);
      colorInput.value = nameColor();
      openTrial(colorBtn);
    };
    let openMenuNow = null;   // the clear/choose menu while it is up
    const openColorMenu = () => {
      if (app.activeProjectId == null || app.storage.incognito) return;
      // The menu is sand like every other popup (projects kebab parity): it forms out
      // of the button and pours back into it, whichever way it is dismissed.
      const btnPoint = () => rectCenter(colorBtn);
      const openMenu = document.getElementById('project-color-menu');
      if (openMenu) {   // toggle off — through its own close(), so the doc listener goes too
        openMenu.__close?.();
        return;
      }
      // No custom colour → there is nothing to clear, and a one-row menu is a detour:
      // straight into the picker (desktop showProjectColorMenu parity).
      if (!app.storage.store.getMeta(app.activeProjectId)?.color) {
        openPicker();
        return;
      }
      const menu = document.createElement('div');
      menu.id = 'project-color-menu';
      menu.className = 'project-menu';
      const close = () => {
        popupOut(menu, btnPoint(), SURFACE_MENU_OUT_MS);
        menu.remove();
        openMenuNow = null;
        document.removeEventListener('mousedown', onDoc, true);
      };
      menu.__close = close;
      openMenuNow = menu;
      const item = (ic, label, onClick) => {
        const b = document.createElement('button');
        b.className = 'project-menu-item btn-icon-text';
        b.innerHTML = `${icon(ic, { size: 15 })}<span>${label}</span>`;
        b.addEventListener('click', ev => { ev.stopPropagation(); close(); onClick(); });
        menu.appendChild(b);
      };
      // The menu shows only WITH a custom colour set (the guard above), so the clear
      // row is always meaningful here.
      item('palette', 'Choose color…', openPicker);
      item('x', 'Default (no color)', () => app.projectTransfer.setProjectColor(app.activeProjectId, ''));
      document.body.appendChild(menu);
      const r = colorBtn.getBoundingClientRect();
      const mw = menu.offsetWidth;
      menu.style.left = `${Math.max(8, Math.min(r.right - mw, window.innerWidth - mw - 8))}px`;
      menu.style.top = `${r.bottom + 6}px`;
      popupIn(menu, btnPoint(), SURFACE_MENU_IN_MS);
      const onDoc = ev => { if (!menu.contains(ev.target)) close(); };
      setTimeout(() => document.addEventListener('mousedown', onDoc, true), 0);
    };
    const clearColor = () => {
      openMenuNow?.__close?.();
      if (app.activeProjectId != null && !app.storage.incognito) app.projectTransfer.setProjectColor(app.activeProjectId, '');
    };
    wireColorButton(colorBtn, { open: openColorMenu, reset: clearColor });
    colorBtn.addEventListener('contextmenu', e => {
      e.preventDefault();
      clearColor();
    });
  }
}
