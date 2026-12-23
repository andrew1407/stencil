// The toolbar's arrangement (Visuals ▸ Top menu look): sections in order, each with its items, either of
// them excluded. Canon: common/config/toolbarLayout.json. Desktop twin: model/toolbarLayout.{hpp,cpp}.
import CANON from '../../../../common/config/toolbarLayout.json' with { type: 'json' };
import { normalizeHex } from './accents.js';
import { lookItem, setLookItem } from './tabLook.js';

export const TOOLBAR_LAYOUT_KEY = 'drawingApp_toolbarLayout';
export const TOOLBAR_CANON = CANON;

const ITEM_HOME = new Map(CANON.sections.flatMap((s) => s.items.map((it) => [it.id, s.id])));
const ITEM_DEF = new Map(CANON.sections.flatMap((s) => s.items.map((it) => [it.id, it])));
export const toolbarItemDef = (id) => ITEM_DEF.get(id) ?? null;
export const isLockedItem = (id) => !!ITEM_DEF.get(id)?.locked;

const cleanTitle = (t, fallback) => {
  const s = String(t ?? '').replace(/\s+/g, ' ').trim().slice(0, CANON.titleMaxLength);
  return s || fallback;
};

// `known`: the item ids this surface has; every other id is left out of the answer.
export const defaultToolbarLayout = (known = null) => normalizeToolbarLayout(null, known);

// Only the first CANON.sectionsMax sections are read; unknown and repeated item ids go, a section
// whose id repeats an earlier one's goes whole, an item the saved layout lacks returns to its home
// section (or a new one of that name at the end), a section left with no item goes, and a locked
// item is never excluded. The desktop twin reads a layout by the same rule.
export const normalizeToolbarLayout = (saved, known = null) => {
  const isKnown = (id) => ITEM_DEF.has(id) && (!known || known.has(id));
  const src = (Array.isArray(saved?.sections) ? saved.sections : CANON.sections).slice(0, CANON.sectionsMax);
  const seenItems = new Set(), seenSections = new Set();
  const sections = [];
  for (const s of src) {
    if (!s || typeof s !== 'object') continue;
    const id = String(s.id ?? '').slice(0, 64) || 'custom';
    if (seenSections.has(id)) continue;
    const canon = CANON.sections.find((c) => c.id === id);
    const items = [];
    for (const it of Array.isArray(s.items) ? s.items : []) {
      const itemId = typeof it === 'string' ? it : it?.id;
      if (!isKnown(itemId) || seenItems.has(itemId)) continue;
      seenItems.add(itemId);
      items.push({ id: itemId, hidden: !!it?.hidden && !isLockedItem(itemId) });
    }
    seenSections.add(id);
    const color = normalizeHex(s.color);
    sections.push({ id, title: cleanTitle(s.title, canon?.title ?? CANON.newSectionTitle), hidden: !!s.hidden, items, ...(color ? { color } : {}) });
  }
  for (const [itemId, home] of ITEM_HOME) {
    if (!isKnown(itemId) || seenItems.has(itemId)) continue;
    let sec = sections.find((s) => s.id === home);
    if (!sec) {
      sec = { id: home, title: CANON.sections.find((c) => c.id === home).title, hidden: false, items: [] };
      sections.push(sec);
    }
    sec.items.push({ id: itemId, hidden: false });
  }
  const kept = sections.filter((s) => s.items.length);
  for (const s of kept) if (s.items.some((it) => isLockedItem(it.id))) s.hidden = false;
  return { sections: kept };
};

export const sameToolbarLayout = (a, b) => JSON.stringify(a) === JSON.stringify(b);
export const isDefaultToolbarLayout = (layout, known = null) =>
  sameToolbarLayout(normalizeToolbarLayout(layout, known), defaultToolbarLayout(known));

// The section's title painted `color` (#rrggbb); an empty or unreadable one is the theme's own, stored as no key.
export const colorToolbarSection = (layout, sectionId, color) => ({
  sections: layout.sections.map((s) => {
    if (s.id !== sectionId) return s;
    const { color: _was, ...rest } = s;
    const hex = normalizeHex(color);
    return hex ? { ...rest, color: hex } : rest;
  }),
});

// "New Section", then "New Section 1", "New Section 2", … — the first not already taken.
export const nextSectionTitle = (taken) => {
  const used = new Set(taken);
  const base = CANON.newSectionTitle;
  if (!used.has(base)) return base;
  for (let n = 1; ; n++) if (!used.has(`${base} ${n}`)) return `${base} ${n}`;
};

export const newSectionId = (taken) => {
  const used = new Set(taken);
  for (let n = 1; ; n++) if (!used.has(`custom${n}`)) return `custom${n}`;
};

const watchers = new Set();
export const onToolbarLayout = (cb) => { watchers.add(cb); return () => watchers.delete(cb); };

export const loadToolbarLayout = (known = null) => {
  let saved = null;
  try { saved = JSON.parse(lookItem(TOOLBAR_LAYOUT_KEY) || 'null'); } catch { saved = null; }
  return normalizeToolbarLayout(saved, known);
};

// Another tab's layout was taken: this one's toolbar and windows follow.
export const announceToolbarLayout = (known = null) => { for (const cb of watchers) cb(loadToolbarLayout(known)); };

// The default is stored as no key at all, so a later canon change reaches an untouched toolbar.
export const saveToolbarLayout = (layout, known = null) => {
  const next = normalizeToolbarLayout(layout, known);
  try {
    setLookItem(TOOLBAR_LAYOUT_KEY, isDefaultToolbarLayout(next, known) ? null : JSON.stringify(next));
  } catch { /* storage refused: this session still applies it */ }
  for (const cb of watchers) cb(next);
  return next;
};

const cloneLayout = (layout) => ({ sections: layout.sections.map((s) => ({ ...s, items: s.items.map((it) => ({ ...it })) })) });
const dropEmpty = (layout) => ({ sections: layout.sections.filter((s) => s.items.length) });

// `index` counts in the target section before the item leaves its own; a section left empty goes.
export const moveToolbarItem = (layout, itemId, toSection, index) => {
  const next = cloneLayout(layout);
  const from = next.sections.find((s) => s.items.some((it) => it.id === itemId));
  const to = next.sections.find((s) => s.id === toSection);
  if (!from || !to) return layout;
  const at = from.items.findIndex((it) => it.id === itemId);
  const [item] = from.items.splice(at, 1);
  let i = index ?? Infinity;
  if (from === to && at < i) i -= 1;
  to.items.splice(Math.max(0, Math.min(i, to.items.length)), 0, item);
  return dropEmpty(next);
};

// `index` counts before the section leaves its place.
export const moveToolbarSection = (layout, sectionId, index) => {
  const next = cloneLayout(layout);
  const at = next.sections.findIndex((s) => s.id === sectionId);
  if (at < 0) return layout;
  const [sec] = next.sections.splice(at, 1);
  const i = Math.max(0, Math.min(at < index ? index - 1 : index, next.sections.length));
  next.sections.splice(i, 0, sec);
  return next;
};

// A new section at the end holding `itemId`, titled the first free "New Section …".
export const newToolbarSection = (layout, itemId) => {
  const id = newSectionId(layout.sections.map((s) => s.id));
  const title = nextSectionTitle(layout.sections.map((s) => s.title));
  const grown = { sections: [...cloneLayout(layout).sections, { id, title, hidden: false, items: [] }] };
  return moveToolbarItem(grown, itemId, id, 0);
};
