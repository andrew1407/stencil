// An accent option row: its preset key and its own colour and contrast ink (--row-hex, --row-ink, data-row-ink),
// which a skin lights a pointed or chosen row in (css/feelstencil/windows.css). Extension twin:
// lib/accent/row.js (tests/portParityFunctions.test.js).
import { onAccentInk, ON_ACCENT_LIGHT } from '../../core/settings/accents.js';

export const accentRow = (a) => {
  const li = document.createElement('li');
  li.className = 'accent-dd-opt';
  li.setAttribute('role', 'option');
  li.dataset.key = a.key;
  li.dataset.rowInk = onAccentInk(a.hex) === ON_ACCENT_LIGHT ? 'light' : 'dark';
  li.style?.setProperty?.('--row-hex', a.hex);
  li.style?.setProperty?.('--row-ink', onAccentInk(a.hex));
  return li;
};
