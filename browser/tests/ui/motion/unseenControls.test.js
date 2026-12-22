// A control changed by a hotkey while its host is folded, parked or faded out (js/utils/onScreen.js): the state
// changes and nothing plays over the page where it would stand (user report), in any motion mode.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDustPage, boxEl, rect } from '../../helpers/dustRig.js';
import { createStubElement } from '../../helpers/dom.js';

const { isSeen } = await import('../../../js/utils/onScreen.js');
const { markSwap, revealControls } = await import('../../../js/ui/motion/control/revealControls.js');
const { revealInPlace } = await import('../../../js/ui/motion/control/modeGhost.js');
const { setChecked } = await import('../../../js/ui/control/swap.js');
const { setMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');

const BASE = { color: 'rgb(20, 20, 20)', backgroundColor: 'rgb(124, 58, 237)', borderTopStyle: 'none', borderTopWidth: '0px',
  borderTopColor: 'rgb(0, 0, 0)', opacity: '1', visibility: 'visible', overflow: 'visible', getPropertyValue: () => '' };
const page = (t) => {
  const p = installDustPage(t, { innerWidth: 800, innerHeight: 600, getComputedStyle: (el) => ({ ...BASE, ...el?.css }) });
  const make = p.doc.createElement.bind(p.doc);
  p.doc.createElement = (tag) => Object.assign(make(tag), { animate: () => ({ finished: new Promise(() => {}) }) });
  return p;
};
const inside = (css, hostBox = rect(0, 0, 800, 200), box = rect(10, 40, 90, 24)) => {
  const host = createStubElement('div', { getBoundingClientRect: () => hostBox, css });
  const el = boxEl(box);
  host.appendChild(el);
  return el;
};
const HIDDEN = {
  'a folded row': () => inside({ overflow: 'hidden' }, rect(0, 40, 800, 0)),
  'a parked strip': () => inside({ opacity: '0' }),
  'a hidden panel': () => inside({ visibility: 'hidden' }),
  'a strip past the edge': () => inside({}, rect(0, -200, 800, 200), rect(10, -100, 90, 24)),
};

test('isSeen: an open host shows its control, a folded, faded, hidden or off-window one does not', (t) => {
  page(t);
  assert.equal(isSeen(inside({ overflow: 'hidden' })), true);
  for (const [name, make] of Object.entries(HIDDEN)) assert.equal(isSeen(make()), false, name);
  const veiled = boxEl(rect(10, 40, 90, 24), { css: { opacity: '0', visibility: 'hidden' } });
  assert.equal(isSeen(veiled), true, 'its own veil is its effect\'s, not a hidden host');
  const strip = inside({ position: 'fixed' });
  createStubElement('div', { getBoundingClientRect: () => rect(0, 0, 800, 0), css: { overflow: 'hidden' } }).appendChild(strip.parentElement);
  assert.equal(isSeen(strip), true, 'a fixed host is not cut by what holds it');
});

for (const mode of ['particles', 'slide', 'transition', 'neon'])
  test(`${mode}: an unseen control takes its new state and mounts nothing on the page`, (t) => {
    const p = page(t);
    setMotionPrefs({ mode });
    for (const [name, make] of Object.entries(HIDDEN)) {
      const word = make();
      let said = '';
      markSwap(word, () => { said = 'Rectangle'; });
      assert.equal(said, 'Rectangle', name);
      const tick = Object.assign(make(), { type: 'checkbox', checked: false });
      setChecked(tick, true);
      assert.equal(tick.checked, true, name);
      const group = make();
      revealControls(group, false);
      assert.equal(group.style.display, 'none', `${name}: gone at once`);
      revealControls(group, true);
      assert.notEqual(group.style.display, 'none', name);
      assert.equal(revealInPlace(make(), true), false, name);
      assert.equal(p.doc.body.children.length, 0, `${name}: nothing over the page`);
    }
  });

test('in an open host the same changes still play', (t) => {
  const p = page(t);
  setMotionPrefs({ mode: 'particles' });
  markSwap(inside({ overflow: 'hidden' }), () => {});
  assert.ok(p.clouds().length > 0);
});
