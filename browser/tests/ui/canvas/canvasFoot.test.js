// The slot under the canvas (js/ui/panel/mainContent.js .canvas-foot): the hint with nothing open, the read-out with a
// picture, which names the pointer being off it; and an empty canvas swallows a zoom wheel at 100% (user request).
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installViewport } from '../../helpers/zoomViewportRig.js';

test('with a picture open and the pointer off it, the read-out says so instead of standing empty', async () => {
  const { updateCoordStatus, POINTER_OUTSIDE } = await import('../../../js/ui/panel/unitDisplay.js');
  const el = { textContent: 'stale' };
  updateCoordStatus({ coordStatus: el, image: {} });
  assert.equal(el.textContent, POINTER_OUTSIDE);
  updateCoordStatus({ coordStatus: el, image: null });
  assert.equal(el.textContent, '', 'with no picture the read-out is folded and blank');
});

// Sharing one grid cell, each folding while the other is in use, is rows in tests/ui/cssContracts/canvas.test.js.
test('the hint and the read-out are the one slot under the canvas', async () => {
  const { StencilMainContent } = await import('../../../js/ui/panel/mainContent.js');
  assert.match(StencilMainContent.inner(), /<div class="canvas-foot">\s*<div class="coord-status" id="coord-status"><\/div>\s*<div class="drop-hint">/,
    'the read-out and the hint, the one slot under the canvas');
});

test('a zoom wheel over the empty canvas is swallowed: no zoom, and no page zoom in its place', async () => {
  const { wireSmoothZoom } = await import('../../../js/ui/bindings/viewport/smoothZoom.js');
  const { app, vp, zp } = installViewport({});
  let wheel = null;
  globalThis.document.addEventListener = (type, fn) => { if (type === 'wheel') wheel = fn; };
  let frames = 0;
  globalThis.requestAnimationFrame = () => { frames += 1; return 0; };
  Object.assign(vp, { contains: () => true, getBoundingClientRect: () => ({ left: 0, top: 0 }) });
  Object.assign(app, { zoomPan: zp, compareReadOnly: () => false, image: null, scale: 1 });
  wireSmoothZoom(app);
  let prevented = 0;
  wheel({ ctrlKey: true, deltaY: -80, deltaMode: 0, clientX: 10, clientY: 10, target: vp, preventDefault() { prevented++; } });
  assert.equal(prevented, 1);
  assert.equal(app.scale, 1);
  assert.equal(frames, 0, 'and no zoom flight is started toward a scale the empty canvas never takes');
});
