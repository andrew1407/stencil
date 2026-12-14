// The zoom buttons' press (js/ui/bindings/viewport/holdZoom.js) over the real ZoomPan on a stepped
// clock: a click lands one ZOOM_CLICK_FACTOR step at any zoom, a hold zooms on from the press with
// no hop and stops on the release, and stop() keeps the view a drag returns to (user report).
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { installViewport } from '../../../helpers/zoomViewportRig.js';
import { createStubElement } from '../../../helpers/dom.js';
import {
  setupHoldZoom, holdStep, heldZoom, HOLD_STEP, CLICK_MS, LAND_MS,
} from '../../../../js/ui/bindings/viewport/holdZoom.js';
import {
  zoomStepAt, ZOOM_CLICK_FACTOR, ZOOM_HOLD_RATE, ZOOM_CLICK_FACTOR_BIG, ZOOM_HOLD_RATE_BIG,
} from '../../../../js/core/zoom/pan.js';

const near = (a, b, msg) => assert.ok(Math.abs(a - b) < 1e-9, `${msg}: ${a} vs ${b}`);
const FRAME = 16;

const rig = (scale = 1) => {
  const view = installViewport({ vpW: 1000, vpH: 700, imgW: 2000, imgH: 1400, scale });
  globalThis.window.addEventListener = () => {};
  const frames = [];
  const clock = {
    t: 0,
    now: () => clock.t,
    frame: (fn) => { frames.push(fn); return frames.length; },
    cancelFrame: (id) => { frames[id - 1] = null; },
    // Advance `ms` a frame at a time, running what each frame asked for.
    run(ms) {
      for (const end = clock.t + ms; clock.t < end;) {
        clock.t += FRAME;
        const due = frames.splice(0);
        for (const fn of due) fn?.();
      }
    },
  };
  const btn = createStubElement('button');
  return { ...view, btn, clock };
};
const press = (btn) => btn.dispatch('mousedown', { button: 0, preventDefault() {} });
const release = (btn) => btn.dispatch('mouseup', {});

test('a click lands one click factor in and out, below 100% as above it', () => {
  for (const [scale, sign] of [[0.43, +1], [0.43, -1], [2.5, +1], [2.5, -1]]) {
    const { app, zp, btn, clock } = rig(scale);
    setupHoldZoom(zp, btn, sign, clock);
    press(btn);
    clock.run(64);
    release(btn);
    clock.run(LAND_MS + 4 * FRAME);
    near(app.scale, scale * ZOOM_CLICK_FACTOR ** sign, `a click from ${scale} toward ${sign}`);
  }
});

test('a hold zooms on from the press at the held rate, no hop, and stops on the release', () => {
  const { app, zp, btn, clock } = rig(0.43);
  setupHoldZoom(zp, btn, +1, clock);
  press(btn);
  const seen = [];
  for (let i = 0; i < 60; i++) { clock.run(FRAME); seen.push([clock.t, app.scale]); }
  for (const [t, s] of seen) near(s, 0.43 * ZOOM_HOLD_RATE ** (t / 1000), `the held zoom at ${t} ms`);
  assert.ok(seen[0][1] < 0.43 * 1.02, `the first frame moved only a frame's worth: ${seen[0][1]}`);
  release(btn);
  const stopped = app.scale;
  clock.run(500);
  assert.equal(app.scale, stopped, 'nothing moves after a held release');
});

test('a second click while the first glides lands two whole steps', () => {
  const { app, zp, btn, clock } = rig(1);
  setupHoldZoom(zp, btn, +1, clock);
  press(btn); clock.run(48); release(btn);
  clock.run(48);
  press(btn); clock.run(48); release(btn);
  clock.run(LAND_MS + 4 * FRAME);
  near(app.scale, ZOOM_CLICK_FACTOR ** 2, 'two clicks');
});

test('stop() ends a press where it stands; the view it began from is reported only while it is still a click', () => {
  const { app, zp, btn, clock } = rig(1);
  const hold = setupHoldZoom(zp, btn, +1, clock);
  assert.equal(hold.pressAnchor(), null, 'nothing before a press');
  const before = zp.viewAnchor();
  press(btn);
  clock.run(96);
  assert.deepEqual(hold.pressAnchor(), before, 'a click-short press reports where it began');
  hold.stop();
  const at = app.scale;
  assert.ok(at > 1 && at < ZOOM_CLICK_FACTOR, `the press moved a little: ${at}`);
  release(btn);
  clock.run(400);
  assert.equal(app.scale, at, 'no click step after stop');
  assert.equal(hold.pressAnchor(), null, 'a stopped press reports none');
  press(btn);
  clock.run(CLICK_MS + 200);
  assert.equal(hold.pressAnchor(), null, 'a long hold reports none: a drag carries on from the zoom it reached');
});

test('under motion None a click lands on its release', () => {
  const { app, zp, btn, clock } = rig(1);
  app.zoomInstant = () => true;
  setupHoldZoom(zp, btn, -1, clock);
  press(btn);
  release(btn);
  near(app.scale, 1 / ZOOM_CLICK_FACTOR, 'at once');
});

test('the click window is where the held zoom reaches the click factor', () => {
  near(heldZoom(1, +1, CLICK_MS), ZOOM_CLICK_FACTOR, 'in');
  near(heldZoom(1, -1, CLICK_MS), 1 / ZOOM_CLICK_FACTOR, 'out');
});

test('the core and the desktop share the click factor and the held rate', () => {
  const hpp = readFileSync(new URL('../../../../../core/state/zoomPan.hpp', import.meta.url), 'utf8');
  const num = (name) => Number(new RegExp(`${name} = ([\\d.]+);`).exec(hpp)?.[1]);
  assert.equal(num('ZOOM_CLICK_FACTOR'), ZOOM_CLICK_FACTOR);
  assert.equal(num('ZOOM_HOLD_RATE'), ZOOM_HOLD_RATE);
  assert.equal(num('ZOOM_CLICK_FACTOR_BIG'), ZOOM_CLICK_FACTOR_BIG);
  assert.equal(num('ZOOM_HOLD_RATE_BIG'), ZOOM_HOLD_RATE_BIG);
  const cpp = readFileSync(new URL('../../../../../desktop/src/app/drag/zoomPress.cpp', import.meta.url), 'utf8');
  assert.equal(Number(/LAND_MS = (\d+);/.exec(cpp)?.[1]), LAND_MS, 'the click glide');
  assert.match(cpp, /core::ZOOM_HOLD_RATE/, 'the desktop holds at the core rate');
  assert.match(cpp, /core::ZOOM_CLICK_FACTOR/, 'the desktop clicks by the core factor');
  assert.match(cpp, /core::ZOOM_CLICK_FACTOR_BIG/, 'and its big keys by the big one');
  assert.match(cpp, /core::ZOOM_HOLD_RATE_BIG/, 'held at the big rate');
});

test('holdStep moves the zoom one fit-drag step either way, inside the limits', () => {
  const { app, zp } = rig();
  const held = (s, sign) => s + sign * zoomStepAt(s, HOLD_STEP);
  holdStep(zp, +1);
  near(app.scale, 1 + HOLD_STEP, 'at 100% a step is HOLD_STEP');
  holdStep(zp, -1);
  holdStep(zp, -1);
  near(app.scale, held(held(1 + HOLD_STEP, -1), -1), 'above 100% it is proportional');
  zp.setZoom(zp.clampScale(1e9));
  holdStep(zp, +1);
  assert.equal(app.scale, zp.clampScale(1e9), 'the top of the range holds');
});
