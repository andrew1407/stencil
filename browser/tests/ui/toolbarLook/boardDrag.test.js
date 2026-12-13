// The Top menu look board's drag (js/ui/toolbarLook/boardDrag.js): a drop lands the item where the placeholder
// stands, and the locked icon dropped into a left-out section shows that section, as Save would.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installMenuDom, descendants } from '../../helpers/menuDom.js';

const doc = installMenuDom();
globalThis.matchMedia = () => ({ matches: true });   // reduced motion: the slide only moves the nodes
const { wireBoardDrag } = await import('../../../js/ui/toolbarLook/boardDrag.js');
const { boardHtml } = await import('../../../js/ui/toolbarLook/markup.js');
const { defaultToolbarLayout, isLockedItem } = await import('../../../js/core/settings/toolbarLayout.js');

// The rig speaks no siblings, clones or hit-testing: each node the drag reaches gets them here.
const sibling = (el, step) => { const kids = el.parentElement?.children ?? []; return kids[kids.indexOf(el) + step] ?? null; };
const extend = (el) => Object.defineProperties(el, {
  previousElementSibling: { get: () => sibling(el, -1), configurable: true },
  nextElementSibling: { get: () => sibling(el, 1), configurable: true },
  cloneNode: { value: () => extend(doc.createElement(el.tagName.toLowerCase())), configurable: true },
  after: { value: (n) => el.parentElement.insertBefore(n, sibling(el, 1)), configurable: true },
});
const make = doc.createElement;
doc.createElement = (tag) => extend(make(tag));

// Presses `from`, moves to `x` over `onto` (the rig's every box spans x 0–100, so x 60 is a right half), lets go.
const drag = (layout, from, onto, x = 10) => {
  const root = doc.createElement('div');
  doc.body.appendChild(root);
  root.innerHTML = boardHtml(layout);
  descendants(root).forEach(extend);
  const committed = [];
  wireBoardDrag(root, { get: () => layout, commit: (next) => committed.push(next) });
  const source = root.querySelector(from), target = root.querySelector(onto);
  doc.elementFromPoint = () => target;
  root.dispatch('pointerdown', { target: source, button: 0, clientX: 0, clientY: 0 });
  root.dispatch('pointermove', { target: source, clientX: x, clientY: 10 });
  root.dispatch('pointerup', { target: source });
  return committed;
};
const dragOnto = (layout, itemId, targetId, x) => drag(layout, `.tl-item[data-item="${itemId}"]`, `.tl-item[data-item="${targetId}"]`, x);
const order = (layout, secId) => layout.sections.find((s) => s.id === secId).items.map((it) => it.id);

test('the locked icon dropped into a left-out section shows that section', () => {
  const base = defaultToolbarLayout();
  const home = base.sections.find((s) => s.items.some((it) => isLockedItem(it.id)));
  const locked = home.items.find((it) => isLockedItem(it.id)).id;
  const other = base.sections.find((s) => s !== home);
  const layout = { sections: base.sections.map((s) => (s === other ? { ...s, hidden: true } : s)) };
  const [next] = dragOnto(layout, locked, other.items[0].id);
  const landed = next.sections.find((s) => s.items.some((it) => it.id === locked));
  assert.deepEqual([landed.id, landed.hidden, landed.items[0].id], [other.id, false, locked]);
});

test('any other icon dropped into a left-out section leaves it left out', () => {
  const base = defaultToolbarLayout();
  const [from, other] = base.sections.filter((s) => !s.items.some((it) => isLockedItem(it.id)));
  const layout = { sections: base.sections.map((s) => (s === other ? { ...s, hidden: true } : s)) };
  const moved = from.items[0].id;
  const [next] = dragOnto(layout, moved, other.items[0].id);
  const landed = next.sections.find((s) => s.items.some((it) => it.id === moved));
  assert.deepEqual([landed.id, landed.hidden], [other.id, true]);
});

test('an item lands on the side of the icon it is dropped on, forward or back within its section', () => {
  const layout = defaultToolbarLayout();
  const items = order(layout, 'projects');
  const rows = [
    [items[0], items[2], 60, [items[1], items[2], items[0], ...items.slice(3)]],   // forward, right half: after it
    [items[0], items[2], 10, [items[1], items[0], ...items.slice(2)]],             // forward, left half: before it
    [items[3], items[0], 10, [items[3], ...items.slice(0, 3), ...items.slice(4)]], // back, left half: first
    [items[3], items[1], 60, [items[0], items[1], items[3], items[2], ...items.slice(4)]],
  ];
  for (const [moved, onto, x, want] of rows) {
    const [next] = dragOnto(layout, moved, onto, x);
    assert.deepEqual(order(next, 'projects'), want, `${moved} onto ${onto} at x ${x}`);
  }
});

test('an icon dropped on the icon it left from moves nothing and commits nothing', () => {
  const layout = defaultToolbarLayout();
  const [first, second] = order(layout, 'projects');
  assert.deepEqual(dragOnto(layout, first, second, 10), []);
});

test('a section dragged by its caption moves to the end or the front', () => {
  const layout = defaultToolbarLayout();
  const ids = layout.sections.map((s) => s.id);
  const head = (id) => `.tl-section[data-section="${id}"] .tl-sec-head`;
  const [toEnd] = drag(layout, head('image'), head('meta'), 60);
  assert.deepEqual(toEnd.sections.map((s) => s.id), [...ids.slice(1), 'image']);
  const [toFront] = drag(layout, head('settings'), head('image'), 10);
  assert.deepEqual(toFront.sections.map((s) => s.id), ['settings', ...ids.slice(0, -1)]);
});

test('an icon dropped on the ＋ tile starts a new section of its own at the end', () => {
  const layout = defaultToolbarLayout();
  const [next] = drag(layout, '.tl-item[data-item="zoom"]', '.tl-new');
  const last = next.sections.at(-1);
  assert.deepEqual([last.items.map((it) => it.id), last.hidden, next.sections.some((s) => s.id === 'zoom')], [['zoom'], false, false],
    'the emptied Zoom section is dropped');
  assert.match(last.title, /^New Section/);
});
