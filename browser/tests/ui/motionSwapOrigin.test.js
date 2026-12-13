// The swap origin (js/ui/motion.js): originOf/originOfId take the control actually on
// screen, decline every invisible one, and fall back to the viewport centre.
import test from 'node:test';
import assert from 'node:assert';
import { themeSwap, originOf, originOfId } from '../../js/ui/motion.js';
import { withDoc, rootStub } from '../helpers/motionRig.js';

// In fullscreen the live toolbar stands in the strip: the one control by that id is the origin while it shows,
// and a document that cannot be queried (a stub, a detached frame) has none — never a throw.
test('originOfId takes the control by its id while it is on screen, and none while it is hidden', () => {
  const mk = (w, h, left, top) => ({
    getBoundingClientRect: () => ({ width: w, height: h, left, top }),
  });
  const prior = globalThis.document;
  let el = mk(38, 38, 356, 304);
  globalThis.document = { querySelector: (sel) => (sel === '#theme-toggle' ? el : null) };
  try {
    assert.deepEqual(originOfId('theme-toggle'), { x: 375, y: 323 });
    assert.equal(originOfId('fullscreen-toggle'), null, 'no control by that id');
    el = mk(0, 0, 0, 0);
    assert.equal(originOfId('theme-toggle'), null);
    globalThis.document = {};
    assert.equal(originOfId('theme-toggle'), null, 'a document with no querySelector');
  } finally { globalThis.document = prior; }
});

// The control's centre, or null when it is not on screen. A rect is not on-screen-ness:
// `visibility:hidden`, `opacity:0` and a parked clone all keep their size. The viewport is 300×400.
const box = (left, top, width, height, extra = {}) => ({ getBoundingClientRect: () => ({ left, top, width, height }), ...extra });
const ORIGIN_OF = [
  ['a control resolves to its centre', box(10, 20, 40, 10), { x: 30, y: 25 }],
  ['an unrendered (0×0) control is declined', box(0, 0, 0, 0), null],
  ['no control is declined', null, null],
  ['laid out but not visible (checkVisibility false) is declined', box(10, 20, 40, 10, { checkVisibility: () => false }), null],
  ['laid out and visible (checkVisibility true) resolves', box(10, 20, 40, 10, { checkVisibility: () => true }), { x: 30, y: 25 }],
  ['parked off the left edge is declined', box(-80, 20, 40, 10), null],
  ['parked off the right edge is declined', box(400, 20, 40, 10), null],
];
for (const [name, control, want] of ORIGIN_OF) {
  test(`originOf: ${name}`, () => {
    const prior = globalThis.window;
    globalThis.window = { innerWidth: 300, innerHeight: 400 };
    try { assert.deepEqual(originOf(control), want); } finally { globalThis.window = prior; }
  });
}

// A control clipped away by an ancestor's overflow is off screen too, though its own style
// says `visible`.
test('originOf declines a control an ancestor clips away', () => {
  const priorCS = globalThis.getComputedStyle;
  const priorWin = globalThis.window;
  globalThis.window = { innerWidth: 1000, innerHeight: 800 };
  const panel = (h) => ({
    parentElement: null,
    getBoundingClientRect: () => ({ left: 0, top: 0, right: 400, bottom: h, width: 400, height: h }),
    __overflow: 'hidden',
  });
  const btn = (parent) => ({
    parentElement: parent,
    getBoundingClientRect: () => ({ left: 20, top: 120, right: 60, bottom: 152, width: 40, height: 32 }),
    checkVisibility: () => true,
  });
  globalThis.getComputedStyle = (n) => ({ overflow: n.__overflow || 'visible',
                                          overflowX: n.__overflow || 'visible',
                                          overflowY: n.__overflow || 'visible' });
  try {
    assert.equal(originOf(btn(panel(0))), null, 'collapsed to nothing — not on screen');
    assert.deepEqual(originOf(btn(panel(300))), { x: 40, y: 136 }, 'open — the button is real');
  } finally { globalThis.getComputedStyle = priorCS; globalThis.window = priorWin; }
});

// The origin is a control or the centre, never the cursor — the same rule as
// desktop/src/app/MainWindow.cpp.
test('with no control to anchor to, themeSwap blooms from the viewport centre', () => {
  const root = rootStub();
  const doc = { documentElement: root,
    startViewTransition: (cb) => { cb(); return { ready: Promise.resolve(), finished: Promise.resolve() }; } };
  const priorWin = globalThis.window;
  globalThis.window = { innerWidth: 300, innerHeight: 400 };
  try {
    withDoc(doc, () => themeSwap(() => {}));
    assert.equal(root.props['--swap-x'], '50%');
    assert.equal(root.props['--swap-y'], '50%');
    // …and a control always outranks that (275/300, 12/400 of the viewport).
    withDoc(doc, () => themeSwap(() => {}, { x: 275, y: 12 }));
    assert.equal(root.props['--swap-x'], '91.667%');
    assert.equal(root.props['--swap-y'], '3%');
  } finally { globalThis.window = priorWin; }
});
