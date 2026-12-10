// A control shown or hidden in its own slot (js/ui/motion/control/modeGhost.js revealInPlace, the project name's buttons and
// the projects row rename's ✓/✗): Transition grows it in and shrinks it out standing, a show mid-shrink grows from
// there, Sliding slides its picture over it, and no motion plays nothing.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDustPage, boxEl, rect } from '../../helpers/dustRig.js';

const { revealInPlace } = await import('../../../js/ui/motion/control/modeGhost.js');
const { setMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');

test('Transition grows a control in and shrinks it out, standing until the shrink lands', (t) => {
  installDustPage(t);
  setMotionPrefs({ mode: 'transition' });
  const el = boxEl(rect(10, 10, 28, 28));
  assert.equal(revealInPlace(el, true), true);
  assert.ok(el.classList.contains('reveal-mode-in'), 'it grows in');
  assert.equal(revealInPlace(el, false), true);
  assert.ok(!el.classList.contains('reveal-mode-in') && el.classList.contains('reveal-mode-out'), 'the grow gives way to the shrink');
  assert.equal(el.style.visibility, 'visible', 'it stands while it shrinks');
  revealInPlace(el, true);
  assert.ok(!el.classList.contains('reveal-mode-out') && el.style.visibility === '', 'shown again mid-shrink: it grows from there');
});

test('Sliding slides a shown control in clear, never hidden: it takes a click under its picture', (t) => {
  const page = installDustPage(t);
  const make = page.doc.createElement.bind(page.doc);
  page.doc.createElement = (tag) => Object.assign(make(tag), { animate: () => ({ finished: new Promise(() => {}) }) });
  setMotionPrefs({ mode: 'slide' });
  const el = boxEl(rect(10, 10, 28, 28));
  assert.equal(revealInPlace(el, true), true);
  assert.equal(el.style.opacity, '0', 'clear under its picture');
  assert.notEqual(el.style.visibility, 'hidden', 'and still hit by the pointer');
  assert.equal(revealInPlace(el, false), true);
  assert.equal(el.style.visibility, 'hidden', 'a hide leaves the page to its picture');
  assert.ok(!el.style.opacity, 'the show\'s veil is given back');
});

test('under dust a control forms at a mark\'s own pace, a hover\'s reveal at its brisker one', async (t) => {
  const { MARK_IN_MS } = await import('../../../js/ui/motion/surface/marks.js');
  const page = installDustPage(t);
  setMotionPrefs({ mode: 'particles' });
  assert.equal(revealInPlace(boxEl(rect(10, 10, 28, 28)), true), true);
  const own = page.delays();
  assert.ok(Math.min(...own) >= MARK_IN_MS, 'the rename\'s ✓/✗ keep the mark\'s clock');
  assert.equal(revealInPlace(boxEl(rect(10, 10, 28, 28)), true, { brisk: true }), true);
  assert.ok(Math.min(...page.delays().slice(own.length)) < MARK_IN_MS, 'the hover is quicker');
});

test('with no motion nothing plays', (t) => {
  installDustPage(t);
  setMotionPrefs({ mode: 'none' });
  const el = boxEl(rect(10, 10, 28, 28));
  assert.equal(revealInPlace(el, true), false);
  assert.ok(!el.classList.contains('reveal-mode-in'));
  assert.equal(revealInPlace(null, true), false);
});
