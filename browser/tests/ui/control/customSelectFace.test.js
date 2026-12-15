// js/ui/control/customSelectFace.js: a select built inside a window that is still hidden measures
// nothing, so it floors at its widest option on its first layout — not on the first open of its
// list, where the box jumped from its value's width to the list's (user report).
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createStubElement, installDom } from '../../helpers/dom.js';

const observers = [];
globalThis.ResizeObserver = class {
  constructor(cb) { this.cb = cb; this.targets = []; this.live = true; observers.push(this); }
  observe(el) { this.targets.push(el); }
  disconnect() { this.live = false; }
};
const element = (tag) => {
  const memo = new Map();
  const node = createStubElement(tag, {
    querySelector: (sel) => memo.get(sel) ?? memo.set(sel, createStubElement('span')).get(sel),
  });
  return node;
};
installDom({ createElement: element });
const { buildSelectFace, fitSelectGroup } = await import('../../../js/ui/control/customSelectFace.js');

// The stub face is 8px a character, as wide as its longest line.
const widest = (el) => Math.max(...String(el.innerHTML).split('<br>').map((l) => l.length));

const select = (labels) => {
  const parent = createStubElement('div', { insertBefore() {} });
  const el = createStubElement('select', { options: labels.map((t) => ({ textContent: t })) });
  el.parentNode = parent;
  return el;
};

test('a hidden select fits its widest option on its first layout, then stops watching', () => {
  const face = buildSelectFace(select(['All', 'Not open elsewhere', 'Local']));
  let laid = false;
  face.cur.getBoundingClientRect = () => ({ width: laid ? widest(face.cur) * 8 : 0 });
  face.fitToWidestOption();
  assert.equal(face.cur.style.minWidth ?? '', '', 'nothing to measure while the window is hidden');
  assert.equal(observers.length, 1);
  assert.deepEqual(observers[0].targets, [face.wrap], 'it waits on its own box');
  let measures = 0;
  const measure = face.cur.getBoundingClientRect;
  face.cur.getBoundingClientRect = () => { measures++; return measure(); };
  face.fitToWidestOption();
  assert.equal(observers.length, 1, 'one watch, however often it is synced while hidden');
  assert.equal(measures, 0, 'and no measure (a forced style pass) on a set while it waits');
  laid = true;
  observers[0].cb();
  assert.equal(face.cur.style.minWidth, `${'Not open elsewhere'.length * 8}px`, 'the widest option, before any open');
  assert.equal(observers[0].live, false, 'and the watch is dropped once it fits');
});

test('a select already laid out fits at once and never watches', () => {
  observers.length = 0;
  const face = buildSelectFace(select(['Name', 'Manual order']));
  face.cur.getBoundingClientRect = () => ({ width: widest(face.cur) * 8 });
  face.fitToWidestOption();
  assert.equal(face.cur.style.minWidth, `${'Manual order'.length * 8}px`);
  assert.equal(observers.length, 0);
});

test('a hidden select fits the moment its window opens, in the turn its flight photographs it', async () => {
  const { EVENTS } = await import('../../../js/eventBus/appBus.js');
  const face = buildSelectFace(select(['All', 'Recently opened']));
  let laid = false;
  face.cur.getBoundingClientRect = () => ({ width: laid ? widest(face.cur) * 8 : 0 });
  face.fitToWidestOption();
  assert.equal(face.cur.style.minWidth ?? '', '');
  laid = true;
  document.dispatch(EVENTS.windowOpened);   // what ui/modal/drag.js showBox publishes
  assert.equal(face.cur.style.minWidth, `${'Recently opened'.length * 8}px`, 'fitted before any observer reports');
});

test('selects sharing a data-cs-group floor at the group\'s widest box; one with no layout keeps its own', () => {
  const member = (labels, extra) => {
    const el = select(labels);
    el.dataset.csGroup = 'edit';
    const face = buildSelectFace(el);
    face.cur.getBoundingClientRect = () => ({ width: widest(face.cur) * 8 });
    face.wrap.querySelector = () => face.cur;
    face.wrap.getBoundingClientRect = () => ({ width: face.wrap.laid === false ? 0 : parseFloat(face.cur.style.minWidth) + extra });
    return { el, face };
  };
  const a = member(['No Filter', 'Sepia'], 30);
  const b = member(['Crop', 'Fit'], 50);
  document.querySelectorAll = () => [a.el, b.el];
  a.face.fitToWidestOption();
  b.face.fitToWidestOption();
  assert.equal(a.face.cur.style.minWidth, '72px', 'the widest box keeps its own floor');
  assert.equal(b.face.cur.style.minWidth, '52px', 'the narrower label grows by its box\'s 20px shortfall');
  b.face.wrap.laid = false;
  fitSelectGroup(a.el);
  assert.equal(b.face.cur.style.minWidth, '32px', 'a box with no layout is no shortfall');
  document.querySelectorAll = () => [];
});

test('a relabel with the same option count fits again, to the new widest label', () => {
  const el = select(['A3 (29.7 × 42)', 'B0 (100 × 141.4)']);
  const face = buildSelectFace(el);
  face.cur.getBoundingClientRect = () => ({ width: widest(face.cur) * 8 });
  face.fitToWidestOption();
  assert.equal(face.cur.style.minWidth, `${'B0 (100 × 141.4)'.length * 8}px`);
  el.options = [{ textContent: 'A3 (11.69 × 16.54)' }, { textContent: 'B0 (39.37 × 55.67)' }];
  face.fitToWidestOption();
  assert.equal(face.cur.style.minWidth, `${'A3 (11.69 × 16.54)'.length * 8}px`, 'cm → in: the wider labels widen the box');
});

// An option's label can carry a paired host's name ("Host · <name>"): the measuring face takes it as text.
test('a hostile option label is measured as text, never as markup', () => {
  const hostile = 'Host · <img src=x onerror=alert(1)>';
  const face = buildSelectFace(select(['Local', hostile]));
  const seen = [];
  let html = '';
  Object.defineProperty(face.cur, 'innerHTML', { get: () => html, set: (v) => { html = String(v); seen.push(html); } });
  face.cur.getBoundingClientRect = () => ({ width: 80 });
  face.fitToWidestOption();
  assert.ok(seen.includes('Local<br>Host · &lt;img src=x onerror=alert(1)&gt;'), 'the labels, escaped, a line each');
  assert.ok(seen.every((m) => !m.includes('<img')), 'no element is made from a label');
});
