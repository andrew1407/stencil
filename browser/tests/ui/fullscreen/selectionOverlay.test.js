// The fullscreen selection overlay comes and goes on the motion mode in force (js/ui/fullscreen/selectionBar.js),
// where it used to snap (user report): it stays laid out for its whole exit, a selection back mid-exit keeps
// it rather than hiding it under the new line, and leaving fullscreen drops it at once.
import test from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';
import { installDustPage, rect, boxEl } from '../../helpers/dustRig.js';
import { setMotionPrefs, motionMs } from '../../../js/ui/motion/motionPrefs.js';
import { FOLD_DUST_OUT_MS } from '../../../js/ui/motion/control/tips.js';
import { fsBarIn, fsBarOut, fsBarSettle, fsBarShown } from '../../../js/ui/fullscreen/selectionBar.js';

// An overlay whose animations are held open until the test lets them finish.
const overlay = (t, mode) => {
  const doc = installDom({ autoCreateById: true });
  t.after(() => doc.restore());
  setMotionPrefs({ mode });
  const runs = [];
  const panel = createStubElement('div', {
    animate(frames, opts) {
      let finish;
      const run = { frames, opts, cancelled: false, finished: new Promise((r) => { finish = r; }) };
      run.cancel = () => { run.cancelled = true; };
      run.finish = () => finish(run);
      runs.push(run);
      return run;
    },
    getAnimations: () => runs.filter((r) => !r.cancelled),
  });
  panel.style.display = 'block';
  return { panel, runs };
};
const settle = () => new Promise((r) => setImmediate(r));

test('motion None hides it at once', (t) => {
  const { panel } = overlay(t, 'none');
  fsBarOut(panel);
  assert.equal(panel.style.display, 'none');
  assert.equal(fsBarShown(panel), false);
});

test('Transition grows it in from its top edge, and shrinks it before it hides', async (t) => {
  const { panel, runs } = overlay(t, 'transition');
  fsBarIn(panel);
  assert.equal(runs.length, 1, 'the entrance plays');
  assert.equal(panel.style.transformOrigin, 'center top');
  fsBarOut(panel);
  assert.equal(runs.length, 2, 'the exit plays');
  assert.equal(panel.style.display, 'block', 'laid out while it shrinks');
  assert.equal(fsBarShown(panel), false, 'already counted as gone, so a selection back plays the entrance');
  fsBarOut(panel);
  assert.equal(runs.length, 2, 'a second hide is the same exit');
  runs[1].finish();
  await settle();
  assert.equal(panel.style.display, 'none');
});

test('a selection back mid-exit keeps it up; leaving fullscreen mid-exit drops it at once', async (t) => {
  const { panel, runs } = overlay(t, 'transition');
  fsBarOut(panel);
  fsBarIn(panel);
  assert.ok(runs[0].cancelled, 'the exit stops where it stands');
  runs[0].finish();
  await settle();
  assert.equal(panel.style.display, 'block', 'a late end of the cut exit hides nothing');
  assert.equal(fsBarShown(panel), true);
  fsBarOut(panel);
  fsBarSettle(panel);
  assert.equal(panel.style.display, 'none');
  assert.ok(runs.at(-1).cancelled);
});

// Particles dust it away past its top edge: it hides once the motes have flown, and leaving fullscreen
// mid-flight drops that wait with the cloud.
test('particles: it hides when its motes have flown; leaving fullscreen first drops the wait', (t) => {
  const page = installDustPage(t);
  setMotionPrefs({ mode: 'particles' });
  t.after(() => setMotionPrefs({ mode: 'particles' }));
  const panel = boxEl(rect(0, 0, 600, 44), { offsetLeft: 0, offsetTop: 0, offsetWidth: 600, offsetHeight: 44 });
  panel.style.display = 'block';
  const waits = () => page.delays().filter((ms) => ms === motionMs(FOLD_DUST_OUT_MS)).length;
  fsBarOut(panel);
  assert.ok(page.clouds().length > 0, 'its motes fly');
  assert.equal(waits(), 1);
  assert.equal(panel.style.display, 'block', 'laid out while they fly');
  page.fire(motionMs(FOLD_DUST_OUT_MS));
  assert.equal(panel.style.display, 'none');
  panel.style.display = 'block';
  fsBarOut(panel);
  assert.equal(waits(), 1);
  fsBarSettle(panel);
  assert.equal(waits(), 0, 'the wait is cleared');
  assert.equal(panel.style.display, 'none');
});
