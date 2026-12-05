import { test } from 'node:test';
import assert from 'node:assert';
import { readFileSync } from 'node:fs';
import { installDom, createStubElement } from '../../helpers/dom.js';

// The coordinates-panel resizer (js/ui/bindings/panelResizer.js): a dragged width is
// re-clamped against the live window on every resize but stored NOWHERE — a reload comes back
// at the CSS default; a panel the user never dragged is left on that default too, never
// pinned to whatever it measures at the time.

// Records every touch too, so a store wrapped in try/catch is still caught.
const storageTouches = [];
const refusingStorage = () => Object.fromEntries(['getItem', 'setItem', 'removeItem'].map((m) =>
  [m, (k) => { storageTouches.push(`${m}(${k})`); throw new Error(`the resizer must not ${m}`); }]));

const setup = ({ winW = 1400, panelW = 405 } = {}) => {
  const style = { props: new Map(), setProperty(k, v) { this.props.set(k, v); }, removeProperty(k) { this.props.delete(k); }, getPropertyValue(k) { return this.props.get(k) || ''; } };
  const doc = installDom({}, {
    window: { innerWidth: winW, listeners: {}, addEventListener(t, fn) { (this.listeners[t] ||= []).push(fn); }, removeEventListener() {} },
    sessionStorage: refusingStorage(), localStorage: refusingStorage(),
  });
  doc.documentElement.style = style;
  doc.body.style = {};
  const resizer = createStubElement('div');
  const width = { now: panelW };
  const panel = createStubElement('aside', { getBoundingClientRect: () => ({ width: width.now, height: 300, left: 0, top: 0, right: width.now, bottom: 300 }) });
  const drag = (to) => {
    resizer.dispatch('pointerdown', { clientX: 1000, preventDefault() {} });
    doc.dispatch('pointermove', { clientX: 1000 - (to - width.now) });
    width.now = to;
    doc.dispatch('pointerup', {});
  };
  return { doc, style, resizer, panel, drag, resize: () => (globalThis.window.listeners.resize || []).forEach((fn) => fn()) };
};

test('an undragged panel keeps the CSS default on load and on resize (no width is pinned)', async () => {
  const { wirePanelResizer } = await import('../../../js/ui/bindings/panelResizer.js');
  // Stacked under the canvas in a narrow window, the panel measures the full width —
  // the value that used to be fed back as a "preference" and ratcheted it up.
  const t = setup({ winW: 700, panelW: 648 });
  try {
    wirePanelResizer(t.resizer, t.panel, { maxFactor: 0.7, track: true });
    assert.strictEqual(t.style.getPropertyValue('--coord-panel-width'), '', 'nothing pinned on load');
    globalThis.window.innerWidth = 2000;
    t.resize();
    assert.strictEqual(t.style.getPropertyValue('--coord-panel-width'), '', 'nothing pinned after a resize either');
  } finally { t.doc.restore(); }
});

test('a dragged width is re-clamped against the live window on every resize, and never stored', async () => {
  const { wirePanelResizer, clampPanelWidth } = await import('../../../js/ui/bindings/panelResizer.js');
  const t = setup({ winW: 1400 });
  try {
    wirePanelResizer(t.resizer, t.panel, { maxFactor: 0.7, track: true });
    t.drag(600);
    assert.strictEqual(t.style.getPropertyValue('--coord-panel-width'), '600px');
    globalThis.window.innerWidth = 700;
    t.resize();
    assert.strictEqual(t.style.getPropertyValue('--coord-panel-width'), `${clampPanelWidth(600, 700)}px`, 'squeezed for the narrow window');
    globalThis.window.innerWidth = 1400;
    t.resize();
    assert.strictEqual(t.style.getPropertyValue('--coord-panel-width'), '600px', 'the preference comes back with the room');
    assert.deepStrictEqual(storageTouches, [], 'a reload comes back at the CSS default: no width is stored');
  } finally { t.doc.restore(); }
});

// Both drag handles must kill .coordinates-panel's width transition (animations/collapse.css):
// an easing curve between the pointer and the panel edge reads as lag, not polish.
test('the suppression rule names both handles, by hooks that exist', async () => {
  const read = (p) => readFileSync(new URL(p, import.meta.url), 'utf8');
  const rule = read('../../../css/animations/collapse.css')
    .match(/^([^{}]*\.coordinates-panel[^{}]*)\{\s*transition:\s*none;\s*\}/m);
  assert.ok(rule, 'the mid-drag width-transition suppression rule is gone');
  const covers = (hook) => rule[1].split(',').some((s) => s.includes(`${hook}.dragging`));
  assert.ok(covers('.panel-resizer'), `in-flow handle uncovered: ${rule[1]}`);
  assert.ok(covers('#fs-panel-resizer'), `fullscreen handle uncovered: ${rule[1]}`);
  const { StencilMainContent } = await import('../../../js/ui/panel/mainContent.js');
  const { fullscreenLayerInner } = await import('../../../js/ui/fullscreen/markup.js');
  assert.match(StencilMainContent.inner(), /<div class="panel-resizer"/, 'no element carries .panel-resizer');
  assert.match(fullscreenLayerInner(), /<div id="fs-panel-resizer">/, 'no element carries #fs-panel-resizer');
});

test('a drag flags its handle while it runs, and only then', async () => {
  const { wirePanelResizer } = await import('../../../js/ui/bindings/panelResizer.js');
  const t = setup();
  try {
    wirePanelResizer(t.resizer, t.panel, { maxFactor: 0.7 });
    t.resizer.dispatch('pointerdown', { clientX: 1000, preventDefault() {} });
    assert.ok(t.resizer.classList.contains('dragging'), 'the drag no longer flags its handle');
    t.doc.dispatch('pointerup', {});
    assert.ok(!t.resizer.classList.contains('dragging'), 'the flag outlives the drag');
  } finally { t.doc.restore(); }
});

test('a double-click gives the panel back the stylesheet\'s default and forgets the dragged width', async () => {
  const { wirePanelResizer } = await import('../../../js/ui/bindings/panelResizer.js');
  const t = setup();
  let ended = 0;
  wirePanelResizer(t.resizer, t.panel, { track: true, onEnd: () => { ended++; } });
  t.drag(520);
  assert.equal(t.style.getPropertyValue('--coord-panel-width'), '520px');
  t.resizer.dispatch('dblclick', { preventDefault() {} });
  assert.equal(t.style.getPropertyValue('--coord-panel-width'), '', 'the CSS default again');
  t.resize();
  assert.equal(t.style.getPropertyValue('--coord-panel-width'), '', 'and a resize pins nothing back');
  assert.ok(ended >= 2, 'the fullscreen list is held through it, as after a drag');
});

test('dispose removes the handle\'s listeners and a drag in flight', async () => {
  const { wirePanelResizer } = await import('../../../js/ui/bindings/panelResizer.js');
  const t = setup();
  const count = (el) => Object.values(el.listeners).reduce((n, a) => n + a.length, 0);
  const before = [count(t.resizer), count(t.doc)];
  const ends = [];
  const { dispose, isDragging } = wirePanelResizer(t.resizer, t.panel, { track: true, onEnd: () => ends.push(1) });
  t.resizer.dispatch('pointerdown', { clientX: 1000, preventDefault() {} });
  assert.ok(isDragging() && count(t.doc) > before[1]);
  dispose();
  assert.deepEqual([count(t.resizer), count(t.doc)], before, 'the handle and the document back to their listeners');
  assert.ok(!isDragging() && !t.resizer.classList.contains('dragging'));
  assert.equal(ends.length, 0, 'a disposed drag ends nothing');
});
