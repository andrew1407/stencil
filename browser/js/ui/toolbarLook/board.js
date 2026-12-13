// The Top menu look board: a working copy of the layout, redrawn after every change. A click excludes or
// restores, the pencil renames, a drag moves an item or a section, and the ＋ tile grows a new section.
import { boardHtml } from './markup.js';
import { notify } from '../../utils.js';
import { wireBoardDrag } from './boardDrag.js';
import { isLockedItem, TOOLBAR_CANON } from '../../core/settings/toolbarLayout.js';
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

// While a name field is open, a press anywhere else ends it, the name kept; on the board that press toggles and
// drags nothing (`swallow(true)` until its click has passed, or the press ended without one). Returns the teardown.
const endOnPressAway = (root, input, end, swallow) => {
  const onPress = (e) => {
    if (e.target === input) return;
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

// The layout with `sec` and everything in it shown: what a double click on a section asks for.
const shownWhole = (layout, sec) => ({
  sections: layout.sections.map((s) => (s === sec ? { ...s, hidden: false, items: s.items.map((it) => ({ ...it, hidden: false })) } : s)),
});

// `onChange(layout)` after each edit; returns { set(layout), get() }.
export const wireBoard = (root, { onChange = () => {} } = {}) => {
  let layout = { sections: [] };

  const render = () => { root.innerHTML = boardHtml(layout); };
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
    const title = secEl.querySelector('.tl-sec-title');
    const input = document.createElement('input');
    input.type = 'text';
    input.className = 'tl-rename-input';
    input.value = sec.title;
    input.maxLength = TOOLBAR_CANON.titleMaxLength;
    input.setAttribute('aria-label', 'Section name');
    title.replaceWith(input);
    input.focus();
    input.select();
    let isDone = false;
    const stopWatching = endOnPressAway(root, input, () => finish(true), (isOn) => { shouldSwallowClick = isOn; });
    const finish = (shouldKeep) => {
      if (isDone) return;
      isDone = true;
      stopWatching();
      const t = input.value.replace(/\s+/g, ' ').trim();
      if (shouldKeep && t && t !== sec.title) commit({ sections: layout.sections.map((s) => (s === sec ? { ...s, title: t } : s)) });
      else render();
    };
    input.addEventListener('keydown', (e) => {   // a key that confirms or drops an IME candidate is the composition's
      if (e.key === 'Enter' && !e.isComposing) { e.preventDefault(); finish(true); }
      if (e.key === 'Escape' && !e.isComposing) { e.preventDefault(); e.stopPropagation(); finish(false); }
    });
    input.addEventListener('blur', () => finish(true));
  };

  // What a click does, by the first of these it lands inside.
  const CLICKS = Object.freeze([
    // In a left-out section an icon is not its own: its click falls through to the section below.
    ['.tl-section:not(.tl-off) .tl-item', (el) => fadeToggle(root, `.tl-item[data-item="${CSS.escape(el.dataset.item)}"]`, () => toggleItem(el.dataset.item))],
    ['.tl-rename', (el) => rename(el.closest('.tl-section'), sectionOf(el))],
    // Its caption, its gaps, its free space.
    ['.tl-section', (el) => fadeToggle(root, `.tl-section[data-section="${CSS.escape(el.dataset.section)}"]`, () => toggleSection(sectionOf(el)))],
  ]);
  root.addEventListener('click', (e) => {
    if (shouldSwallowClick) { shouldSwallowClick = false; return; }
    if (e.detail > 1 || e.target.closest('input')) return;   // a double's second click is the double's
    for (const [sel, handle] of CLICKS) {
      const el = e.target.closest(sel);
      if (el) { handle(el); return; }
    }
  });

  // A double click shows the section and everything in it: icons, checks, selects and fields alike.
  root.addEventListener('dblclick', (e) => {
    const secEl = e.target.closest('.tl-section');
    if (!secEl || e.target.closest('input, .tl-rename')) return;
    fadeToggle(root, `.tl-section[data-section="${CSS.escape(secEl.dataset.section)}"]`, () => commit(shownWhole(layout, sectionOf(secEl))));
  });

  wireBoardDrag(root, { get: () => layout, commit });

  return {
    set: (next) => { layout = next; render(); },
    get: () => layout,
  };
};
