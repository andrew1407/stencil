// ui/canvas/dropHintFit.js: the drop hint shows whole (up to two lines) or folds away, and comes back once it fits;
// it is measured on an unseen copy, so its own fold never skews the reading.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { fitDropHint, hintOverflows, HINT_UNFIT_CLASS, HINT_PROBE_CLASS } from '../../../js/ui/canvas/dropHintFit.js';

test('hintOverflows: one or two lines fit, a third does not', () => {
  assert.equal(hintOverflows(16 + 12, 16, 12), false);
  assert.equal(hintOverflows(32 + 12, 16, 12), false);
  assert.equal(hintOverflows(48 + 12, 16, 12), true);
});

const classSet = () => {
  const set = new Set();
  return { set, add: (c) => set.add(c), remove: (c) => set.delete(c), toggle: (c, on) => (on ? set.add(c) : set.delete(c)) };
};
const rig = (wrapped, at = { width: 400, text: 'Drop a picture' }) => {
  let onResize = null, disconnected = false, probes = 0;
  const host = { children: new Set(), appendChild: (c) => { host.children.add(c); c.parent = host; } };
  const hint = {
    parentElement: host, classList: classSet(), style: {}, setAttribute() {},
    getBoundingClientRect: () => ({ width: at.width, height: 0 }),
    get textContent() { return at.text; },
    cloneNode: () => {
      probes++;
      const copy = { classList: classSet(), style: {}, setAttribute() {},
        remove: () => host.children.delete(copy),
        getBoundingClientRect: () => ({ height: copy.style.whiteSpace === 'nowrap' ? 16 + 12 : wrapped() }) };
      return copy;
    },
  };
  const win = {
    getComputedStyle: (el) => ({ paddingTop: '6px', paddingBottom: '6px', probe: el.classList.set.has(HINT_PROBE_CLASS) }),
    ResizeObserver: class { constructor(fn) { onResize = fn; } observe() {} disconnect() { disconnected = true; } },
  };
  return { hint, host, win, resize: () => onResize(), gone: () => disconnected, probes: () => probes };
};

test('a hint past two lines folds away, comes back when the page widens, and leaves no copy behind', () => {
  let h = 60;
  const at = { width: 400, text: 'Drop a picture' };
  const r = rig(() => h, at);
  const dispose = fitDropHint(r.hint, r.win);
  assert.ok(r.hint.classList.set.has(HINT_UNFIT_CLASS));
  h = 44;
  at.width = 520;
  r.resize();
  assert.ok(!r.hint.classList.set.has(HINT_UNFIT_CLASS));
  assert.equal(r.host.children.size, 0, 'every measuring copy is removed');
  assert.equal(r.probes(), 2);
  dispose();
  assert.ok(r.gone());
});

// The fold animates the hint's own height, which resizes the observed host on every frame of it.
test('a host resize that moves neither the width nor the words measures nothing; either one measures again', () => {
  const at = { width: 400, text: 'Drop a picture' };
  const r = rig(() => 60, at);
  fitDropHint(r.hint, r.win);
  for (let i = 0; i < 20; i++) r.resize();
  assert.equal(r.probes(), 1, 'twenty frames of the fold cost no copy');
  at.width = 401;
  r.resize();
  at.text = 'Drop a picture or a video';
  r.resize();
  assert.equal(r.probes(), 3);
});
