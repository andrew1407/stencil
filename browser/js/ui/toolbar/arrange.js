// Lays the live toolbar out by a Top-menu-look layout (core/settings/toolbarLayout.js): the real nodes move,
// so every id-wired control keeps working, and an excluded one waits in a hidden holder. Desktop twin:
// app/toolbar/ToolbarBuilderArrange.cpp.
import { TOOLBAR_CANON, loadToolbarLayout, onToolbarLayout, isDefaultToolbarLayout } from '../../core/settings/toolbarLayout.js';

// Each item's elements, moved as one in this order.
export const ITEM_PARTS = Object.freeze({
  saveImage: ['#save-image'], copyImage: ['#copy-image'], shareImage: ['#share-image'], openIn: ['#open-in-btn'],
  openImage: ['#load-image-btn', '#open-image-btn'], copyProject: ['#copy-project-btn'],
  description: ['#description-btn'], keywords: ['#keywords-btn'], links: ['#links-btn'],
  projects: ['#projects-btn'], saveProject: ['#save-project-btn'], openProject: ['#open-project-btn'],
  liveSync: ['#live-sync-btn'], deleteProject: ['#delete-project-btn'],
  connect: ['#connect-btn'], pair: ['#pair-rtc-btn'], chat: ['#chat-btn'], voiceChat: ['#voice-chat-btn'],
  filter: ['#image-filter', '#filter-color'], pageFit: ['#page-fit', '#crop-image', '#page-anchor-group'],
  flip: ['#flip-horizontal'], rotateLeft: ['#rotate-left'], rotateRight: ['#rotate-right'], undo: ['#undo'], redo: ['#redo'],
  blankColor: ['#blank-color-btn', '#blank-color-input'],
  lineColor: ['label[for="line-color"]', '#line-color'], lineThickness: ['label[for="line-thickness"]', '#line-thickness'],
  lineStyle: ['#line-style'], pointColor: ['label[for="point-color"]', '#point-color'],
  pointSize: ['label[for="point-size"]', '#point-size'], drawToggle: ['#draw-toggle'], drawMode: ['#draw-mode-toggle'],
  compare: ['label[for="compare-mode"]', '#compare-mode'], showPoints: ['#show-points'], showLines: ['#show-lines'],
  clearLines: ['#clear-all-lines'], zoom: ['.zoom-controls'], pageSize: ['#page-size'],
  units: ['#unit-select', '#custom-size-group'], formula: ['#allow-formulas', '#formula-inputs'],
  console: ['#console-btn'], script: ['#script-btn'], copyLayout: ['#copy-json-btn'], downloadJson: ['#download-json'],
  uploadJson: ['#upload-json', '#upload-json-btn'], clearProject: ['#clear-storage'],
  incognito: ['#incognito-toggle'], fullscreen: ['#fullscreen-toggle'], theme: ['#theme-toggle'],
  shortcuts: ['#settings-btn'], visuals: ['#visuals-btn'], help: ['#info-btn'],
});
export const TOOLBAR_ITEM_IDS = new Set(Object.keys(ITEM_PARTS));

// Shown only with an image (ui/control/state.js swaps every [data-needs-image] with #image-actions).
const GATED = new Set(['#save-image', '#copy-image', '#share-image', '#open-in-btn', '#open-image-btn', '#copy-project-btn']);
const EMPTY_STATE = '#load-image-btn';
const STOPS = '.ctrl-section-row, #image-actions, [data-needs-image], .toolbar-parking';

// The node that stands in the row for `el`: a select's themed wrapper, a checkbox's label.
const slotOf = (el) => {
  let n = el;
  while (n.parentElement && !n.parentElement.matches(STOPS)) n = n.parentElement;
  return n.parentElement ? n : el;
};

const SPANS = '[data-needs-image], #image-actions';

// The rows' own box: found once, as it stands in the fullscreen strip while that mode is on (fullscreen/hosted.js).
const controlsOf = (root) => (root.tbControls ??= root.querySelector('#controls-body .controls'));
// `sel` in the rows, else in the parking.
const findIn = (root, sel) => controlsOf(root)?.querySelector(sel) ?? root.querySelector(`.toolbar-parking ${sel}`);

const sectionsOf = (root) => {
  root.tbCustom ??= new Map();
  root.tbSections ??= (() => {
    const els = [...(controlsOf(root)?.querySelectorAll(':scope > .ctrl-section') ?? [])];
    return new Map(TOOLBAR_CANON.sections.map((s, i) => [s.id, els[i]]).filter(([, el]) => el));
  })();
  return root.tbSections;
};

const parkingOf = (root) => {
  const had = root.querySelector(':scope > .toolbar-parking');
  if (had) return had;
  const parking = document.createElement('div');
  parking.className = 'toolbar-parking';
  parking.hidden = true;
  root.append(parking);
  return parking;
};

const makeSection = () => {
  const el = document.createElement('div');
  el.className = 'ctrl-section';
  el.innerHTML = '<div class="ctrl-section-label"></div><div class="ctrl-section-row"></div>';
  return el;
};

const gatedSpanOf = (root, sectionId, el) => {
  if (sectionId === 'image') return findIn(root, '#image-actions');
  const had = el.querySelector(':scope > .ctrl-section-row > [data-needs-image]');
  if (had) return had;
  const span = document.createElement('span');
  span.dataset.needsImage = '';
  span.style.cssText = 'align-items:center;gap:4px;';
  span.style.display = findIn(root, '#image-actions')?.style.display ?? 'none';
  return span;
};

// Every slot resolved before anything moves: a row rebuilt early would otherwise drop a later section's node.
const slotsOf = (root) => {
  const pairs = Object.values(ITEM_PARTS).flat().map((sel) => [sel, findIn(root, sel)]).filter(([, node]) => node);
  return new Map(pairs.map(([sel, node]) => [sel, slotOf(node)]));
};

// A node no item names (a slot's hidden menu, its file input) rides with the slot it follows in the markup.
const companionsOf = (root, owned) => {
  root.tbCompanions ??= new Map([...owned].map((slot) => {
    const tail = [];
    for (let n = slot.nextElementSibling; n && !owned.has(n) && !n.matches(SPANS); n = n.nextElementSibling) tail.push(n);
    return [slot, tail];
  }));
  return root.tbCompanions;
};

// Where one part of an item goes, by what it is: parked, into the section's image-only span, as the
// empty-state Open button, or straight into the row.
const PLACE = Object.freeze({
  parked: (run, at) => at.parking.append(...run),
  gated: (run, at) => { at.gated.push(...run); if (!at.nodes.includes(at.span)) at.nodes.push(at.span); },
  emptyState: (run, at) => { at.emptyState = run; },
  row: (run, at) => at.nodes.push(...run),
});
const placeKind = (sel, isOff) => (isOff ? 'parked' : GATED.has(sel) ? 'gated' : sel === EMPTY_STATE ? 'emptyState' : 'row');

// Fills one section's row; true when it holds anything to show.
const fillSection = (root, sec, el, { slots, owned, withTail, riders, parking }) => {
  const label = el.querySelector('.ctrl-section-label');
  label.textContent = sec.title;
  label.style.color = sec.color ?? '';
  if (sec.color) label.style.setProperty('--section-ink', sec.color); else label.style.removeProperty('--section-ink');
  const row = el.querySelector('.ctrl-section-row');
  const at = { parking, span: gatedSpanOf(root, sec.id, el), nodes: [], gated: [], emptyState: null };
  for (const item of sec.items) {
    for (const sel of ITEM_PARTS[item.id] ?? []) {
      const slot = slots.get(sel);
      if (slot) PLACE[placeKind(sel, item.hidden || sec.hidden)](withTail(slot), at);
    }
  }
  at.span.replaceChildren(...at.gated);
  if (at.emptyState) at.nodes.splice(Math.max(0, at.nodes.indexOf(at.span)), 0, ...at.emptyState);
  if (sec.id === 'image' && !at.nodes.includes(at.span)) parking.append(at.span);
  const rest = [...row.children].filter((n) => !owned.has(n) && !riders.has(n) && !n.matches(SPANS));
  row.replaceChildren(...at.nodes, ...rest);
  return !sec.hidden && at.nodes.some((n) => owned.has(n) || n === at.span);
};

// Returns the sections now in the toolbar, for the caller's resize watch.
export const arrangeToolbar = (root, layout) => {
  const controls = controlsOf(root);
  if (!controls || !layout?.sections) return [];
  const defaults = sectionsOf(root);
  const parking = parkingOf(root);
  const slots = slotsOf(root);
  const owned = new Set(slots.values());
  const companions = companionsOf(root, owned);
  const ctx = {
    slots, owned, parking,
    withTail: (slot) => [slot, ...(companions.get(slot) ?? [])],
    riders: new Set([...companions.values()].flat()),
  };
  const placed = [];
  for (const sec of layout.sections) {
    const el = defaults.get(sec.id) ?? root.tbCustom.get(sec.id) ?? root.tbCustom.set(sec.id, makeSection()).get(sec.id);
    const isShown = fillSection(root, sec, el, ctx);
    if (!isShown) { parking.append(el); continue; }
    controls.append(el);
    placed.push(el);
  }
  const live = new Set(layout.sections.map((s) => s.id));
  for (const [id, el] of defaults) if (!live.has(id)) parking.append(el);
  for (const [id, el] of root.tbCustom) if (!live.has(id)) { el.remove(); root.tbCustom.delete(id); }
  return placed;
};

// An untouched toolbar keeps its markup as written; a saved layout, and each one saved later, moves the real
// nodes. `onArranged(sections)` after each; returns the unsubscribe.
export const followToolbarLayout = (root, onArranged = () => {}) => {
  sectionsOf(root);   // found at home: a first layout may be saved while the rows stand in the fullscreen strip
  const arrange = (layout) => onArranged(arrangeToolbar(root, layout));
  const saved = loadToolbarLayout(TOOLBAR_ITEM_IDS);
  if (!isDefaultToolbarLayout(saved, TOOLBAR_ITEM_IDS)) arrange(saved);
  return onToolbarLayout(arrange);
};
