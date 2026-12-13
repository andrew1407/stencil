// The space under the selected-line bar (js/ui/panel/selectionBarMotion.js): a run cut while the motion is off
// is forgotten with it, so the next entrance eases open from shut, not from where the cut run left the margin.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDustDom, rect, boxEl } from '../../helpers/dustRig.js';

installDustDom({ docOpts: { autoCreateById: true }, style: { marginBottom: '0px', marginTop: '0px' } });
const { barIn, barOut } = await import('../../../js/ui/panel/selectionBarMotion.js');
const { setMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');

test('a slot cut with the motion off is dropped: the next entrance opens from shut', (t) => {
  t.after(() => setMotionPrefs({ mode: 'particles' }));
  const runs = [];
  const panel = boxEl(rect(0, 0, 600, 44), {
    animate(frames, opts) {
      const run = { frames, opts, finished: new Promise(() => {}), cancel() { run.cancelled = true; } };
      runs.push(run);
      return run;
    },
    getAnimations: () => runs.filter((r) => !r.cancelled),
  });
  panel.style.display = 'none';
  const point = () => ({ x: 300, y: 60 });
  const slots = () => runs.filter((r) => 'marginBottom' in r.frames[0]);
  setMotionPrefs({ mode: 'transition' });
  barIn(panel, point);
  assert.equal(slots().length, 1, 'its space opens');
  setMotionPrefs({ mode: 'none' });
  barOut(panel, point);
  assert.ok(slots()[0].cancelled, 'the open run is cut');
  assert.equal(panel.style.display, 'none', 'and the bar hides at once');
  setMotionPrefs({ mode: 'transition' });
  barIn(panel, point);
  const [from, to] = slots().at(-1).frames.map((f) => parseFloat(f.marginBottom));
  assert.ok(from <= -44 && to === 0, `from the bar's whole height to nothing (${from} → ${to})`);
});

const animRig = (box) => {
  const runs = [];
  const panel = boxEl(box, { animate: (frames) => { const run = { frames, finished: new Promise(() => {}), cancel() {} }; runs.push(run); return run; } });
  panel.style.display = 'none';
  return { panel, runs };
};

test('a bar resting wholly out of view appears with no cloud and no slot', (t) => {
  t.after(() => setMotionPrefs({ mode: 'particles' }));
  setMotionPrefs({ mode: 'transition' });
  const { panel, runs } = animRig(rect(0, -100, 600, 44));
  barIn(panel, () => ({ x: 300, y: 60 }));
  assert.equal(panel.style.display, 'block');
  assert.equal(runs.length, 0);
});

test('the scroll the page anchor took for the bar is undone and held off while its slot runs', (t) => {
  const root = { style: { overflowAnchor: '' } };
  const scrolls = [];
  const saved = { scrollingElement: document.scrollingElement };
  Object.assign(globalThis, { scrollY: 100, scrollX: 0, scrollTo: (x, y) => { scrolls.push(y); globalThis.scrollY = y; } });
  Object.defineProperty(document, 'scrollingElement', { value: root, configurable: true });
  t.after(() => {
    setMotionPrefs({ mode: 'particles' });
    for (const k of ['scrollY', 'scrollX', 'scrollTo']) delete globalThis[k];
    Object.defineProperty(document, 'scrollingElement', { value: saved.scrollingElement, configurable: true });
  });
  setMotionPrefs({ mode: 'transition' });
  const box = rect(0, 200, 600, 44);
  const { panel, runs } = animRig(box);
  panel.getBoundingClientRect = () => { if (globalThis.scrollY === 100) globalThis.scrollY = 324; return rect(0, 200 - 224, 600, 44); };
  barIn(panel, () => ({ x: 300, y: 60 }));
  assert.deepEqual(scrolls, [100], 'the page goes back to where it stood');
  assert.equal(root.style.overflowAnchor, 'none', 'and stops chasing the canvas while the space opens');
  assert.ok(runs.some((r) => 'marginBottom' in r.frames[0]), 'the slot opens in view');
});
