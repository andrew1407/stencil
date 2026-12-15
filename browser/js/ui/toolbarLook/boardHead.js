// A Top menu look section's head: the rename field with its ✓/✗ (the projects' own name editor) and the
// title's colour, tried live while the picker drags. Desktop twin: dialogs/toolbarLook/ToolbarLookBoardHead.cpp.
import { icon } from '../icons.js';
import { wireNameEditor } from '../../utils.js';
import { revealInPlace } from '../motion/control/modeGhost.js';
import { revealControls } from '../motion/control/revealControls.js';
import { colorTrial } from '../bindings/controls/colorTrial.js';
import { wireColorButton } from '../control/reset/dblReset.js';
import { normalizeHex } from '../../core/settings/accents.js';
import { TOOLBAR_CANON } from '../../core/settings/toolbarLayout.js';

export const EMPTY_TITLE_REASON = 'A section needs a name';
export const cleanSectionTitle = (v) => String(v ?? '').replace(/\s+/g, ' ').trim();

const chip = (glyph, cls, tip) => {
  const b = document.createElement('button');
  b.type = 'button';
  b.className = `name-edit-btn tl-edit-chip ${cls}`;
  b.innerHTML = icon(glyph, { size: 14 });
  b.dataset.title = tip;
  return b;
};

// While a name field is open, a press anywhere else ends it, the name kept when it is one; on the board that press
// toggles and drags nothing (`swallow(true)` until its click has passed, or the press ended without one). The teardown.
const endOnPressAway = (root, editor, end, swallow) => {
  const onPress = (e) => {
    if (editor.contains(e.target)) return;
    if (root.contains(e.target)) {
      e.stopPropagation();
      swallow(true);
      document.addEventListener('pointerup', () => setTimeout(() => swallow(false)), { once: true, capture: true });
    }
    end();
  };
  document.addEventListener('pointerdown', onPress, true);
  return () => document.removeEventListener('pointerdown', onPress, true);
};

// The caption becomes a field and the head's buttons give way to ✓/✗: ✓ only for a changed name that is not
// empty, Enter = ✓, Escape or ✗ drop it. `keep(title)` takes a new name, `drop()` puts the head back.
export const renameSection = (root, secEl, sec, { keep, drop, swallow }) => {
  const head = secEl.querySelector('.tl-sec-head');
  const editor = document.createElement('span');
  editor.className = 'tl-rename-wrap';
  const input = document.createElement('input');
  input.type = 'text';
  input.className = 'tl-rename-input';
  input.value = sec.title;
  input.maxLength = TOOLBAR_CANON.titleMaxLength;
  input.setAttribute('aria-label', 'Section name');
  const accept = chip('check', 'name-edit-accept', 'Save name (Enter)');
  const cancel = chip('x', 'name-edit-cancel', 'Cancel (Esc)');
  editor.append(input, accept, cancel);
  secEl.style.width = `${secEl.getBoundingClientRect().width}px`;   // held while renaming; the next render lets go
  head.classList.add('tl-renaming');
  head.querySelector('.tl-sec-title').replaceWith(editor);
  revealInPlace(accept, true);
  revealInPlace(cancel, true);
  input.focus();
  input.select();
  let isDone = false;
  const finish = (title) => {
    if (isDone) return;
    isDone = true;
    stopWatching();
    revealInPlace(accept, false);
    revealInPlace(cancel, false);
    if (title && title !== sec.title) keep(title);
    else drop();
  };
  const typed = () => cleanSectionTitle(input.value);
  const stopWatching = endOnPressAway(root, editor, () => finish(typed()), swallow);
  const marked = () => input.classList.toggle('tl-invalid', !typed());
  wireNameEditor(input, accept, cancel, {
    alwaysShow: true,
    current: () => sec.title,
    validate: (v) => (cleanSectionTitle(v) ? { ok: true, reason: '' } : { ok: false, reason: EMPTY_TITLE_REASON }),
    commit: () => finish(typed()),
    cancel: () => finish(null),
  });
  input.addEventListener('input', marked);
  input.addEventListener('keydown', (e) => { if (e.key === 'Escape') e.stopPropagation(); });   // the window stays open
  input.addEventListener('blur', () => finish(typed()));
};

// `rgb(r, g, b)` as #rrggbb: what an uncoloured caption wears, for the picker to open at.
const hexOf = (css) => {
  const m = /rgba?\((\d+)[,\s]+(\d+)[,\s]+(\d+)/.exec(css ?? '');
  return m ? `#${m.slice(1, 4).map((n) => Number(n).toString(16).padStart(2, '0')).join('')}` : '#80868f';
};

const sectionEl = (root, id) => root.querySelector(`.tl-section[data-section="${CSS.escape(id)}"]`);

// Paints a section's caption `color` ('' = the theme's); the palette chip keeps its ink.
const paint = (root, id, color) => {
  for (const el of sectionEl(root, id)?.querySelectorAll('.tl-sec-title') ?? []) {
    el.style.color = color || '';
    if (color) el.style.setProperty('--section-ink', color); else el.style.removeProperty('--section-ink');
  }
};

// The colour standing on the board: the caption repainted, the reset chip coming or going in the motion in force.
export const showSectionColor = (root, id, color) => {
  paint(root, id, color);
  revealControls(sectionEl(root, id)?.querySelector('.tl-color-reset'), !!color, 'inline-flex');
};

// `colorOf(id)` the section's stored colour, `recolor(id, color)` a new one ('' = the default). Returns `wire()`,
// run after each render to arm the palettes: a click opens the picker, a double-click goes back to the default.
export const wireTitleColor = (root, input, { colorOf, recolor }) => {
  let target = null;   // the section the picker is open for
  const openTrial = input && colorTrial(input, {
    onTry: (v) => { if (target) paint(root, target, normalizeHex(v) ?? colorOf(target)); },
    onCommit: (v) => {
      const id = target;
      target = null;
      if (id) recolor(id, normalizeHex(v) ?? '');
    },
  });
  const open = (btn, id) => {
    if (!openTrial) return;
    target = id;
    input.value = colorOf(id) || hexOf(getComputedStyle(sectionEl(root, id).querySelector('.tl-sec-title')).color);
    openTrial(btn);
  };
  return () => {
    for (const btn of root.querySelectorAll('.tl-color')) {
      const id = btn.closest('.tl-section').dataset.section;
      wireColorButton(btn, { open: () => open(btn, id), reset: () => recolor(id, '') });
    }
  };
};
