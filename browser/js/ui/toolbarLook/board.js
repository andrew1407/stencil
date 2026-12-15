// The Top menu look board: a working copy of the layout, redrawn after every change. A click excludes or
// restores, the pencil renames, the palette colours a title, a drag moves an item or a section, and the ＋ tile grows a new section.
import { boardHtml } from './markup.js';
import { notify } from '../../utils.js';
import { wireBoardDrag } from './boardDrag.js';
import { isLockedItem, colorToolbarSection, sameToolbarLayout } from '../../core/settings/toolbarLayout.js';
import { renameSection, wireTitleColor, showSectionColor } from './boardHead.js';
import { motionReduced } from '../motion/motionPrefs.js';

const FADE_MS = 150;   // ms, the board's own 0.15s transitions
// What a toggle changes: the item or section, and each item a section carries.
const faceOf = (el) => { const s = getComputedStyle(el); return { opacity: s.opacity, backgroundColor: s.backgroundColor, color: s.color }; };
const facesIn = (root, sel) => {
  const el = root.querySelector(sel);
  return el ? [[sel, faceOf(el)], ...[...el.querySelectorAll('.tl-item')].map((it) => [`.tl-item[data-item="${CSS.escape(it.dataset.item)}"]`, faceOf(it)])] : [];
};
// `act` re-renders the board: each face eases out of the one it had into the one it has now. Both ends are named:
// a lone keyframe is where an animation ENDS, which played it backwards and snapped (a blink).
const fadeToggle = (root, sel, act) => {
  const was = motionReduced() ? [] : facesIn(root, sel);
  act();
  for (const [key, from] of was) {
    const now = root.querySelector(key);
    now?.animate([from, faceOf(now)], { duration: FADE_MS, easing: 'ease-out' });
  }
};

// The layout with `sec` and everything in it shown: what a double click on a section asks for.
const shownWhole = (layout, sec) => ({
  sections: layout.sections.map((s) => (s === sec ? { ...s, hidden: false, items: s.items.map((it) => ({ ...it, hidden: false })) } : s)),
});

// The head's own buttons and the name field: never a toggle, a drag or a double click of the section.
const HEAD_PARTS = 'input, .tl-head-btn, .tl-edit-chip';

// `onChange(layout)` after each edit, `colorInput` the title colour's picker; returns { set(layout), get() }.
export const wireBoard = (root, { onChange = () => {}, colorInput = null } = {}) => {
  let layout = { sections: [] };

  const colorOf = (id) => layout.sections.find((s) => s.id === id)?.color ?? '';
  // A colour lands on the board standing, so its reset chip comes and goes in the motion in force; the same one
  // still settles a colour tried on the caption back to it.
  const recolor = (id, color) => {
    const next = colorToolbarSection(layout, id, color);
    const isSame = sameToolbarLayout(next, layout);
    layout = next;
    showSectionColor(root, id, colorOf(id));
    if (!isSame) onChange(layout);
  };
  const armPalettes = wireTitleColor(root, colorInput, { colorOf, recolor });
  const render = () => { root.innerHTML = boardHtml(layout); armPalettes(); };
  const commit = (next) => { layout = next; render(); onChange(layout); };
  const sectionOf = (el) => layout.sections.find((s) => s.id === el?.closest('.tl-section')?.dataset.section);

  const toggleItem = (id) => {
    if (isLockedItem(id)) { notify('That icon opens this window, so it always stays in the menu', 'info'); return; }
    commit({ sections: layout.sections.map((s) => ({ ...s, items: s.items.map((it) => (it.id === id ? { ...it, hidden: !it.hidden } : it)) })) });
  };
  const toggleSection = (sec) => {
    if (!sec.hidden && sec.items.some((it) => isLockedItem(it.id))) {
      notify('This section holds the icon that opens this window, so it always stays in the menu', 'info');
      return;
    }
    commit({ sections: layout.sections.map((s) => (s === sec ? { ...s, hidden: !s.hidden } : s)) });
  };

  let shouldSwallowClick = false;   // the press that ended a rename is not also a click on the board
  const rename = (secEl, sec) => {
    if (sec.hidden) return;   // a left-out section is not renamed
    renameSection(root, secEl, sec, {
      keep: (title) => commit({ sections: layout.sections.map((s) => (s === sec ? { ...s, title } : s)) }),
      drop: render,
      swallow: (isOn) => { shouldSwallowClick = isOn; },
    });
  };

  // What a click does, by the first of these it lands inside.
  const CLICKS = Object.freeze([
    // In a left-out section an icon is not its own: its click falls through to the section below.
    ['.tl-section:not(.tl-off) .tl-item', (el) => fadeToggle(root, `.tl-item[data-item="${CSS.escape(el.dataset.item)}"]`, () => toggleItem(el.dataset.item))],
    ['.tl-rename', (el) => rename(el.closest('.tl-section'), sectionOf(el))],
    ['.tl-color-reset', (el) => recolor(sectionOf(el).id, '')],
    [HEAD_PARTS, () => {}],
    // Its caption, its gaps, its free space.
    ['.tl-section', (el) => fadeToggle(root, `.tl-section[data-section="${CSS.escape(el.dataset.section)}"]`, () => toggleSection(sectionOf(el)))],
  ]);
  root.addEventListener('click', (e) => {
    if (shouldSwallowClick) { shouldSwallowClick = false; return; }
    if (e.detail > 1) return;   // a double's second click is the double's
    for (const [sel, handle] of CLICKS) {
      const el = e.target.closest(sel);
      if (el) { handle(el); return; }
    }
  });

  // A double click shows the section and everything in it: icons, checks, selects and fields alike.
  root.addEventListener('dblclick', (e) => {
    const secEl = e.target.closest('.tl-section');
    if (!secEl || e.target.closest(HEAD_PARTS)) return;
    fadeToggle(root, `.tl-section[data-section="${CSS.escape(secEl.dataset.section)}"]`, () => commit(shownWhole(layout, sectionOf(secEl))));
  });

  wireBoardDrag(root, { get: () => layout, commit });

  return {
    set: (next) => { layout = next; render(); },
    get: () => layout,
  };
};
