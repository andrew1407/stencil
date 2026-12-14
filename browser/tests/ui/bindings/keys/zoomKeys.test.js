// The zoom keys (js/ui/bindings/keys/zoomKeys.js) press as the − / + buttons do: a tap is one ×1.2
// step (×2 with Shift), a hold zooms on from the keydown at ×2/s (×4/s) with no jump until the key, a
// modifier or the window's focus goes, and the OS's auto-repeat adds nothing (user report).
import test from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../../helpers/dom.js';
import {
  ZOOM_CLICK_FACTOR, ZOOM_HOLD_RATE, ZOOM_CLICK_FACTOR_BIG, ZOOM_HOLD_RATE_BIG,
} from '../../../../js/core/zoom/pan.js';
import { LAND_MS, clickMs, PRESS_BIG } from '../../../../js/ui/bindings/viewport/holdZoom.js';

const win = createStubElement('window');
const doc = installDom({}, { window: win });
const { wireZoomKeys } = await import('../../../../js/ui/bindings/keys/zoomKeys.js');

const near = (a, b, msg) => assert.ok(Math.abs(a - b) < 1e-9 * Math.max(1, b), `${msg}: ${a} vs ${b}`);
const FRAME = 16;

// A zoom that keeps only its scale, and a clock stepped a frame at a time.
const rig = (scale = 1) => {
  const app = { scale, selectedLines: [], selectedLineIdx: -1, lines: [], compareReadOnly: () => false };
  app.zoomPan = {
    app,
    viewAnchor: () => ({ scale: app.scale, fit: false, ix: 0, iy: 0 }),
    restoreAnchor: (a) => { app.scale = a.scale; },
    clampScale: (s) => Math.max(0.05, Math.min(32, s)),
  };
  const frames = [];
  const clock = {
    t: 0,
    now: () => clock.t,
    frame: (fn) => { frames.push(fn); return frames.length; },
    cancelFrame: (id) => { frames[id - 1] = null; },
    run(ms) {
      for (const end = clock.t + ms; clock.t < end;) {
        clock.t += FRAME;
        for (const fn of frames.splice(0)) fn?.();
      }
    },
  };
  return { app, clock };
};
const down = (code, over = {}) => ({ type: 'keydown', code, key: code, altKey: true, repeat: false, ...over });
const up = (code, key = code) => doc.dispatch('keyup', { type: 'keyup', code, key });

test('a tap lands exactly one ×1.2 step in or out, gliding there', () => {
  for (const sign of [+1, -1]) {
    const { app, clock } = rig(0.43);
    const keys = wireZoomKeys(app, clock);
    keys.key(down('ArrowUp'), sign);
    clock.run(48);
    up('ArrowUp');
    clock.run(FRAME);
    assert.ok(app.scale !== 0.43 * ZOOM_CLICK_FACTOR ** sign, 'still gliding');
    clock.run(LAND_MS + 4 * FRAME);
    near(app.scale, 0.43 * ZOOM_CLICK_FACTOR ** sign, `a tap toward ${sign}`);
    keys.dispose();
  }
});

test('a hold zooms on at ×2/s from the keydown, no jump, through auto-repeat, and stops on keyup', () => {
  const { app, clock } = rig(1);
  const keys = wireZoomKeys(app, clock);
  keys.key(down('ArrowUp'), +1);
  clock.run(FRAME);
  assert.ok(app.scale < 1.02, `one frame in, one frame's worth: ${app.scale}`);
  for (let i = 0; i < 60; i++) {
    if (i % 3 === 0) keys.key(down('ArrowUp', { repeat: true }), +1);
    clock.run(FRAME);
    near(app.scale, ZOOM_HOLD_RATE ** (clock.t / 1000), `the held zoom at ${clock.t} ms`);
  }
  up('ArrowUp');
  const stopped = app.scale;
  clock.run(500);
  assert.equal(stopped, app.scale, 'nothing moves after a held keyup');
  keys.dispose();
});

test('releasing the modifier or losing focus ends a hold', () => {
  for (const end of [() => up('AltLeft', 'Alt'), () => win.dispatch('blur', {})]) {
    const { app, clock } = rig(1);
    const keys = wireZoomKeys(app, clock);
    keys.key(down('Equal'), -1);
    clock.run(640);
    end();
    const stopped = app.scale;
    near(stopped, ZOOM_HOLD_RATE ** (-640 / 1000), 'held 640 ms');
    clock.run(500);
    assert.equal(app.scale, stopped, 'and no further');
    keys.dispose();
  }
});

test('quick repeated taps add up exactly', () => {
  const { app, clock } = rig(1);
  const keys = wireZoomKeys(app, clock);
  for (let i = 0; i < 3; i++) {
    keys.key(down('ArrowUp'), +1);
    clock.run(32);
    up('ArrowUp');
    clock.run(48);
  }
  clock.run(LAND_MS + 4 * FRAME);
  near(app.scale, ZOOM_CLICK_FACTOR ** 3, 'three taps');
  keys.dispose();
});

test('the big keys: a tap is one ×2 step, a hold ×4/s', () => {
  const { app, clock } = rig(1);
  const keys = wireZoomKeys(app, clock);
  keys.key(down('ArrowDown', { shiftKey: true }), -1, true);
  clock.run(96);
  up('ArrowDown');
  clock.run(LAND_MS + 4 * FRAME);
  near(app.scale, 1 / ZOOM_CLICK_FACTOR_BIG, 'a big tap out');
  near(clickMs(PRESS_BIG), 500, 'the big tap window: ×4/s reaches ×2 in half a second');
  const start = app.scale;
  const t0 = clock.t;
  keys.key(down('Equal', { shiftKey: true }), +1, true);
  clock.run(800);
  near(app.scale, start * ZOOM_HOLD_RATE_BIG ** ((clock.t - t0) / 1000), 'a big hold in');
  up('Equal');
  keys.dispose();
});

test('without a key event (a menu) it is one tap; dispose removes its listeners', () => {
  const { app, clock } = rig(2);
  const keys = wireZoomKeys(app, clock);
  keys.key(undefined, +1);
  clock.run(LAND_MS + 4 * FRAME);
  near(app.scale, 2 * ZOOM_CLICK_FACTOR, 'one step');
  keys.dispose();
  keys.key(down('ArrowUp'), +1);
  up('ArrowUp');
  clock.run(400);
  assert.equal(app.scale > 2 * ZOOM_CLICK_FACTOR, true, 'a press after dispose is unwatched, so it holds on');
  win.dispatch('blur', {});
  const after = app.scale;
  clock.run(100);
  assert.ok(app.scale > after, 'nor does a blur reach it');
});

test('the keydown loop routes Alt+ArrowUp, Alt+Shift+ArrowDown and Alt+= into the press', async () => {
  const { wireKeyboard } = await import('../../../../js/ui/bindings/keys/keyboard.js');
  const frames = [];
  let t = 0;
  globalThis.performance = { now: () => t };
  globalThis.requestAnimationFrame = (fn) => { frames.push(fn); return frames.length; };
  globalThis.cancelAnimationFrame = (id) => { frames[id - 1] = null; };
  const run = (ms) => { for (const end = t + ms; t < end;) { t += FRAME; for (const fn of frames.splice(0)) fn?.(); } };
  const { app } = rig(1);
  Object.assign(app, { tooltip: { refresh() {}, coordLatch: { on: false } }, canvas: { style: {} } });
  wireKeyboard(app);
  const press = (code, key, sign, shiftKey = false, repeat = false) => doc.dispatch('keydown',
    { type: 'keydown', code, key, altKey: true, shiftKey, ctrlKey: false, metaKey: false, repeat, preventDefault() {} });
  for (const [code, key, sign, shift, factor] of [
    ['ArrowUp', 'ArrowUp', +1, false, ZOOM_CLICK_FACTOR], ['Equal', '=', +1, false, ZOOM_CLICK_FACTOR],
    ['ArrowDown', 'ArrowDown', -1, true, 1 / ZOOM_CLICK_FACTOR_BIG], ['Minus', '–', -1, false, 1 / ZOOM_CLICK_FACTOR],
  ]) {
    const from = app.scale;
    press(code, key, sign, shift);
    run(32);
    press(code, key, sign, shift, true);
    up(code, key);
    run(LAND_MS + 4 * FRAME);
    near(app.scale, from * factor, `a tap of ${code}`);
  }
  const from = app.scale;
  const t0 = t;
  press('ArrowUp', 'ArrowUp', +1);
  for (let i = 0; i < 20; i++) { press('ArrowUp', 'ArrowUp', +1, false, true); run(50); }
  up('ArrowUp');
  near(app.scale, from * ZOOM_HOLD_RATE ** ((t - t0) / 1000), 'a 1 s hold through auto-repeat');
});
