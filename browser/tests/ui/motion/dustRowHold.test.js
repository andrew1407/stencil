// A row's leave that holds its slot open before folding (js/ui/motion/dust/row.js, a recipe's `fly` answering ms):
// hidden, shown and hidden again inside that hold, the slot folds once, from the second hide's hold — the first
// one's timer is gone, not left to fold the row from its middle.
import { test } from 'node:test';
import assert from 'node:assert/strict';

const timers = new Map();
let seq = 0;
globalThis.setTimeout = (fn, ms) => { timers.set(++seq, { fn, ms }); return seq; };
globalThis.clearTimeout = (id) => { timers.delete(id); };
globalThis.getComputedStyle = () => ({ paddingTop: '0', paddingBottom: '0', marginBottom: '0', flexDirection: 'column', rowGap: '0' });
const { setMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');
setMotionPrefs({ mode: 'slide' });
const { makeDustRow } = await import('../../../js/ui/motion/dust/row.js');

const rowEl = () => {
  const slides = [];
  const el = { style: { removeProperty() {} }, scrollHeight: 40, parentElement: {},
    animate: (frames) => { slides.push(frames.at(-1).height); return { cancel() {}, finished: new Promise(() => {}) }; } };
  return { el, slides };
};
const fire = () => { for (const [id, t] of [...timers]) { timers.delete(id); t.fn(); } };

test('hide, show and hide inside the hold: one fold, from the last hide, and no timer left behind', () => {
  const { el, slides } = rowEl();
  const HOLD = 300;
  const sync = makeDustRow(el, 'block', () => el, { fly: (_, show) => (show ? true : HOLD) });
  sync(true, false);
  sync(false, true);
  sync(true, true);
  const opened = slides.length;
  sync(false, true);
  assert.equal(timers.size, 1, 'the first hide\'s hold was cleared');
  fire();
  assert.deepEqual(slides.slice(opened), ['0px'], 'the slot folds once');
  assert.equal(timers.size, 0);
});

test('shown again inside the hold, the row stays open: the leave never folds it', () => {
  const { el, slides } = rowEl();
  const sync = makeDustRow(el, 'block', () => el, { fly: (_, show) => (show ? true : 300) });
  sync(true, false);
  sync(false, true);
  sync(true, true);
  const opened = slides.length;
  fire();
  assert.equal(slides.length, opened, 'no fold after it came back');
  assert.equal(timers.size, 0);
});
