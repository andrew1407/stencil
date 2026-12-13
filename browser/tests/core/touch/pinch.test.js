// The two-finger pinch (js/core/touch/pinch.js): the image point under the fingers at the start
// stays under their midpoint at every scale, a burst of moves writes once with the newest span,
// and the end lands the pending frame before the level is handed back to ZoomPan.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';
import { beginPinch, pinchTo, applyPinchFrame, endPinch } from '../../../js/core/touch/pinch.js';

const touch = (x, y) => ({ clientX: x, clientY: y });
const rig = ({ scale = 1, origin = { x: 0, y: 0 }, scroll = { x: 0, y: 0 } } = {}) => {
  const dom = installDom();
  dom.register('canvas-container', createStubElement('div', { offsetLeft: origin.x, offsetTop: origin.y }));
  const viewport = { scrollLeft: scroll.x, scrollTop: scroll.y, getBoundingClientRect: () => ({ left: 20, top: 50 }) };
  const calls = [];
  const app = {
    scale,
    canvas: { width: 400, height: 300, style: {}, classList: createStubElement('canvas').classList },
    zoomPan: {
      clampScale: (s) => Math.min(8, Math.max(0.25, s)),
      setZoomInputValue: (v) => calls.push(['input', v]),
      setZoom: (s, persist) => calls.push(['setZoom', s, persist]),
    },
  };
  return { app, viewport, calls };
};
// The image point the client point (x, y) shows, as the viewport is scrolled and scaled.
const imagePointAt = (app, viewport, origin, x, y) => ({
  x: (x - 20 + viewport.scrollLeft - origin.x) / app.scale,
  y: (y - 50 + viewport.scrollTop - origin.y) / app.scale,
});

test('the image point pinched stays under the moving midpoint as the span grows', () => {
  const origin = { x: 30, y: 10 };
  const { app, viewport } = rig({ scale: 2, origin, scroll: { x: 100, y: 40 } });
  const st = beginPinch(app, viewport, touch(120, 150), touch(220, 150));
  const held = imagePointAt(app, viewport, origin, 170, 150);
  assert.deepEqual({ x: st.imgX, y: st.imgY }, held, 'the anchor is the image point under the midpoint, less the centring margin');
  assert.ok(app.canvas.classList.contains('zoom-no-transition'), 'no CSS glide fights the fingers');

  pinchTo(app, st, touch(100, 160), touch(300, 160));   // twice the span, midpoint moved to (200, 160)
  assert.equal(app.scale, 2, 'a move only stashes: nothing is written before the frame');
  applyPinchFrame(app, viewport, st);
  assert.equal(app.scale, 4);
  assert.deepEqual([app.canvas.style.width, app.canvas.style.height], ['1600px', '1200px']);
  // Zoomed in, the canvas overflows the frame, so its centring margin is gone: origin 0.
  const now = imagePointAt(app, viewport, { x: 0, y: 0 }, 200, 160);
  assert.ok(Math.abs(now.x - held.x) < 1e-9 && Math.abs(now.y - held.y) < 1e-9, `the anchor moved: ${JSON.stringify(now)}`);
});

test('a burst of moves lands once, on the newest span, clamped to the zoom range', () => {
  const { app, viewport, calls } = rig();
  const st = beginPinch(app, viewport, touch(0, 0), touch(100, 0));
  pinchTo(app, st, touch(0, 0), touch(150, 0));
  pinchTo(app, st, touch(0, 0), touch(300, 0));
  applyPinchFrame(app, viewport, st);
  assert.equal(app.scale, 3, 'the newest span, not the first');
  assert.deepEqual(calls, [['input', 300]], 'one write for the burst');
  assert.equal(st.pending, null);
  pinchTo(app, st, touch(0, 0), touch(100000, 0));
  applyPinchFrame(app, viewport, st);
  assert.equal(app.scale, 8, 'never past the range');
  pinchTo(app, st, touch(0, 0), touch(0.001, 0));
  applyPinchFrame(app, viewport, st);
  assert.equal(app.scale, 0.25);
});

test('two fingers on one point start a pinch that cannot divide by zero', () => {
  const { app, viewport } = rig();
  const st = beginPinch(app, viewport, touch(50, 50), touch(50, 50));
  pinchTo(app, st, touch(40, 50), touch(60, 50));
  assert.ok(Number.isFinite(st.pending.scale), `scale ${st.pending.scale}`);
});

test('the end lands the frame still pending, cancels its rAF, and persists that level', (t) => {
  const { app, viewport, calls } = rig();
  const cancelled = [];
  globalThis.cancelAnimationFrame = (id) => cancelled.push(id);
  t.after(() => { delete globalThis.cancelAnimationFrame; });
  const st = beginPinch(app, viewport, touch(0, 0), touch(100, 0));
  pinchTo(app, st, touch(0, 0), touch(250, 0));
  st.raf = 7;
  endPinch(app, st, () => applyPinchFrame(app, viewport, st));
  assert.deepEqual(cancelled, [7]);
  assert.equal(st.raf, null);
  assert.deepEqual(calls, [['input', 250], ['setZoom', 2.5, true]], 'the last span the fingers held is the level kept');
  assert.ok(!app.canvas.classList.contains('zoom-no-transition'));

  const idle = rig();
  const still = beginPinch(idle.app, idle.viewport, touch(0, 0), touch(100, 0));
  endPinch(idle.app, still, () => assert.fail('nothing was pending'));
  assert.deepEqual(idle.calls, [['setZoom', 1, true]]);
});
