// The playstencil wave's frame loop (lib/playstencil/wave.js): started, it holds one animation frame and one resize
// listener; stopped, both are given back, and a resize burst refits once a frame.
import test from 'node:test';
import assert from 'node:assert/strict';
import { installDom, stubDoc, stubEl } from '../../helpers/domStub.js';
import { startWave } from '../../../src/lib/playstencil/wave.js';
import { WAVE } from '../../../src/lib/playstencil/rules.js';

const ctx2d = () => new Proxy({}, {
  get: (o, k) => (k in o ? o[k] : k === 'createLinearGradient' ? () => ({ addColorStop() {} })
    : k === 'getImageData' ? () => ({ data: [0, 0, 0, 255] }) : () => {}),
  set: (o, k, v) => { o[k] = v; return true; },
});

const loop = () => {
  const frames = new Map();
  let next = 1;
  return {
    frames,
    requestAnimationFrame: (fn) => { frames.set(next, fn); return next++; },
    cancelAnimationFrame: (id) => { frames.delete(id); },
  };
};

test('a started wave holds one frame and one resize listener; the stop gives both back', () => {
  const win = loop();
  const resize = new Set();
  const restore = installDom({
    ...win,
    addEventListener: (t, fn) => { if (t === 'resize') resize.add(fn); },
    removeEventListener: (t, fn) => { if (t === 'resize') resize.delete(fn); },
    matchMedia: () => ({ matches: false }),
  });
  try {
    const view = { ...win, innerWidth: 320, innerHeight: 200, devicePixelRatio: 2, performance: { now: () => 0 } };
    const doc = stubDoc({ defaultView: view, createElement: () => stubEl('canvas', { getContext: ctx2d }) });
    const canvas = stubEl('canvas', { getContext: ctx2d });
    const stop = startWave(doc, canvas);
    assert.equal(win.frames.size, 1);
    assert.equal(resize.size, 1);
    assert.equal(canvas.width, Math.round(320 * Math.min(2, WAVE.dprMax)), 'the canvas fits the window at its capped ratio');
    const [id, tick] = [...win.frames][0];
    win.frames.delete(id);
    tick(16);
    assert.equal(win.frames.size, 1, 'each frame asks for exactly the next');
    for (const fn of [...resize]) { fn(); fn(); }
    assert.equal(win.frames.size, 2, 'a resize burst waits for one frame');
    stop();
    assert.equal(resize.size, 0, 'the resize listener is gone');
    assert.equal(win.frames.size, 0, 'no frame is left pending');
  } finally { restore(); }
});
