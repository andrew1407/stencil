// The playstencil wave's painter and loop (js/ui/playstencil/wave.js): a painted strand is rules.js strandAt point for
// point, the edge fade is built on a fit and never on a frame, the loop repaints once a 42 ms frame of the page's
// clock, and a resize puts the frame straight back.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDom } from '../../helpers/dom.js';
import { WAVE, strandAt, centreAt, sparkleSeeds } from '../../../js/ui/playstencil/rules.js';

const { paintWave, startWave } = await import('../../../js/ui/playstencil/wave.js');

// A 2D context that records its lines and counts its gradients and clears.
const recorder = () => {
  const made = { lines: [], gradients: 0, clears: 0 };
  let line = null;
  const ctx = new Proxy({
    beginPath() { line = []; },
    moveTo(x, y) { line?.push([x, y]); },
    lineTo(x, y) { line?.push([x, y]); },
    stroke() { made.lines.push(line); line = null; },
    arc() { line = null; },
    clearRect() { made.clears++; },
    createLinearGradient() { made.gradients++; return { addColorStop() {} }; },
  }, { get: (o, k) => (k in o ? o[k] : () => {}), set: (o, k, v) => { o[k] = v; return true; } });
  return { ctx, made };
};

test('every painted strand is the rule\'s strand, point for point, after the glow\'s three passes down the centre', () => {
  const { ctx, made } = recorder();
  const t = 3.21, w = 400, h = 300;
  paintWave(ctx, sparkleSeeds(WAVE.sparkles), { line: '#fff', dot: '#fff' }, t, w, h);
  let at = 0;
  for (const r of WAVE.ribbons) {
    for (let pass = 0; pass < 3; pass++) {
      const glow = made.lines[at++];
      assert.equal(glow.length, WAVE.steps + 1);
      assert.equal(glow[40][1], centreAt(r, 40 / WAVE.steps, t) * h);
    }
    for (let i = 0; i < r.strands; i++) {
      const drawn = made.lines[at++];
      for (const n of [0, 17, WAVE.steps]) {
        assert.equal(drawn[n][0], (n / WAVE.steps) * w);
        assert.equal(drawn[n][1], strandAt(r, i, n / WAVE.steps, t) * h, `ribbon strand ${i} at step ${n}`);
      }
    }
  }
  assert.equal(at, made.lines.length, 'nothing else is stroked');
  assert.equal(made.gradients, 0, 'the painter builds no gradient of its own');
});

test('the loop repaints once a 42 ms frame, builds its fade on a fit alone, and a resize redraws at once', (t) => {
  const frames = [];
  const resizes = [];
  const doc = installDom({}, {
    requestAnimationFrame: (fn) => frames.push(fn),
    cancelAnimationFrame: () => {},
    matchMedia: () => ({ matches: false }),
    window: { addEventListener: (type, fn) => { if (type === 'resize') resizes.push(fn); } },
  });
  t.after(() => doc.restore());
  const { ctx, made } = recorder();
  const view = { innerWidth: 320, innerHeight: 200, devicePixelRatio: 1, requestAnimationFrame: (fn) => frames.push(fn),
    cancelAnimationFrame: () => {} };
  const stop = startWave({ defaultView: view }, { getContext: () => ctx, style: {} });
  assert.equal(made.gradients, 1, 'one fade for the fit');
  const step = (now) => frames.shift()(now);
  step(100);
  assert.equal(made.clears, 1, 'the first frame paints');
  step(110);
  step(125);
  assert.equal(made.clears, 1, 'the same 42 ms frame is not painted again');
  step(130);
  assert.equal(made.clears, 2, 'the next one is');
  assert.equal(made.gradients, 1, 'and no frame built a gradient');
  assert.equal(resizes.length, 1, 'the loop listens for the window\'s resize');
  resizes[0]();
  while (frames.length > 1) frames.shift()(140);
  assert.equal(made.gradients, 2, 'a refit builds the fade again');
  assert.ok(made.clears >= 3, 'and the frame goes straight back on the cleared canvas');
  stop();
});


// The rig a loop runs in: frames by id, queued by the page and the view alike, the window's resize handlers, and the
// ids cancelled. `run(now)` runs what is queued and what that queues, a bounded number of rounds.
const loopRig = (t) => {
  const frames = new Map(), resizes = [], cancelled = [];
  let next = 0;
  const raf = (fn) => { frames.set(++next, fn); return next; };
  const doc = installDom({}, {
    requestAnimationFrame: raf,
    cancelAnimationFrame: () => {},
    matchMedia: () => ({ matches: false }),
    window: { addEventListener: (type, fn) => { if (type === 'resize') resizes.push(fn); } },
  });
  t.after(() => doc.restore());
  const view = { innerWidth: 320, innerHeight: 200, devicePixelRatio: 1, requestAnimationFrame: raf,
    cancelAnimationFrame: (id) => { cancelled.push(id); frames.delete(id); } };
  const run = (now, rounds = 20) => {
    for (let i = 0; i < rounds && frames.size; i++) {
      const due = [...frames.values()];
      frames.clear();
      for (const fn of due) fn(now);
    }
  };
  return { doc, frames, resizes, cancelled, view, run };
};

test('stopping the loop drops its queued frame and its resize: a later resize repaints nothing', (t) => {
  const { frames, resizes, cancelled, view, run } = loopRig(t);
  const { ctx, made } = recorder();
  const stop = startWave({ defaultView: view }, { getContext: () => ctx, style: {} });
  run(100, 1);
  const [queued] = frames.keys();
  stop();
  assert.deepEqual([cancelled, frames.size], [[queued], 0], 'the queued frame is dropped');
  const before = { ...made, lines: made.lines.length };
  resizes.at(-1)();
  run(500);
  assert.deepEqual({ ...made, lines: made.lines.length }, before, 'no refit, no frame');
});

test('the sky: one layer at a time, a retint restarts its wave, and the shed takes the layer and the loop away', async (t) => {
  const { doc, frames, cancelled, view } = loopRig(t);
  const { setPlayStencilSky, retintPlayStencilSky, SKY_CLASS } = await import('../../../js/ui/playstencil/sky.js');
  const { ctx } = recorder();
  doc.defaultView = view;
  const make = doc.createElement;
  doc.createElement = (tag) => Object.assign(make(tag), tag === 'canvas' ? { getContext: () => ctx } : {},
    { append(...kids) { for (const k of kids) this.appendChild(k); } });
  const skies = () => doc.body.children.filter((c) => c.className === SKY_CLASS);
  setPlayStencilSky(doc, true);
  setPlayStencilSky(doc, true);
  assert.deepEqual([skies().length, cancelled.length, frames.size], [1, 1, 1], 'a second wear replaces the first layer and its loop');
  retintPlayStencilSky(doc);
  assert.deepEqual([skies().length, cancelled.length, frames.size], [1, 2, 1], 'a retint keeps the layer and restarts its loop');
  setPlayStencilSky(doc, false);
  assert.deepEqual([skies().length, cancelled.length, frames.size], [0, 3, 0], 'the shed takes both away');
  retintPlayStencilSky(doc);
  assert.deepEqual([frames.size, cancelled.length], [0, 3], 'with no sky worn, a retint starts nothing');
});
