// The slot under the canvas (js/ui/panel/mainContent.js .canvas-foot): the hint with nothing open, the read-out with a
// picture, which names the pointer being off it; and an empty canvas swallows a zoom wheel at 100% (user request).
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { installViewport } from '../../helpers/zoomViewportRig.js';

test('with a picture open and the pointer off it, the read-out says so instead of standing empty', async () => {
  const { updateCoordStatus, POINTER_OUTSIDE } = await import('../../../js/ui/panel/unitDisplay.js');
  const el = { textContent: 'stale' };
  updateCoordStatus({ coordStatus: el, image: {} });
  assert.equal(el.textContent, POINTER_OUTSIDE);
  updateCoordStatus({ coordStatus: el, image: null });
  assert.equal(el.textContent, '', 'with no picture the read-out is folded and blank');
});

test('the hint and the read-out share one grid cell, each folding while the other is in use', () => {
  const css = readFileSync(new URL('../../../css/layout/canvas/frame.css', import.meta.url), 'utf8');
  assert.match(css, /\.canvas-foot > :is\(\.coord-status, \.drop-hint\) \{ grid-area: 1 \/ 1;/);
  assert.match(css, /body\.canvas-empty \.coord-status \{\s*opacity: 0; max-height: 0;/);
  assert.match(css, /\.drop-hint-keys \{ white-space: nowrap; \}/, 'the key combination wraps whole');
  const html = readFileSync(new URL('../../../js/ui/panel/mainContent.js', import.meta.url), 'utf8');
  assert.match(html, /<div class="canvas-foot">\s*<div class="coord-status" id="coord-status"><\/div>\s*<div class="drop-hint">/);
});

test('a zoom wheel over the empty canvas is swallowed: no zoom, and no page zoom in its place', async () => {
  const { wireSmoothZoom } = await import('../../../js/ui/bindings/viewport/smoothZoom.js');
  const { app, vp, zp } = installViewport({});
  let wheel = null;
  globalThis.document.addEventListener = (type, fn) => { if (type === 'wheel') wheel = fn; };
  globalThis.requestAnimationFrame = () => 0;
  Object.assign(vp, { contains: () => true, getBoundingClientRect: () => ({ left: 0, top: 0 }) });
  Object.assign(app, { zoomPan: zp, compareReadOnly: () => false, image: null, scale: 1 });
  wireSmoothZoom(app);
  let prevented = 0;
  wheel({ ctrlKey: true, deltaY: -80, deltaMode: 0, clientX: 10, clientY: 10, target: vp, preventDefault() { prevented++; } });
  assert.equal(prevented, 1);
  assert.equal(app.scale, 1);
});
