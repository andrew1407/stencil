// js/core/zoom/animation.js under interface motion None (app.zoomInstant, wired in js/ui/bindings/index.js): the fit
// and ± zooms land on the frame they are asked for, with no eased frame in between (user request).
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installViewport } from '../../helpers/zoomViewportRig.js';

// Frames are held, never run: whatever the zoom shows before one runs is what the user sees at once.
const holdFrames = () => {
  const seen = { held: [] };
  globalThis.requestAnimationFrame = (cb) => { seen.held.push(cb); return seen.held.length; };
  globalThis.cancelAnimationFrame = () => {};
  return seen;
};

test('motion None: fit to window lands at once, never through a frame', () => {
  const { app, vp, zp } = installViewport({ scale: 3 });
  vp.scrollLeft = 400; vp.scrollTop = 250;
  app.zoomInstant = () => true;
  holdFrames();
  const fit = zp.fitScale();
  zp.zoomToFit();
  assert.equal(app.scale, fit, 'at the fit before any frame runs');
  assert.equal(zp.fitShown, fit, 'landed through fitToWindow');
  assert.equal(app.zoomAnimRaf, null);
});

test('motion None: a ± zoom lands at once too; any other mode still glides', () => {
  const { app, zp } = installViewport();
  app.zoomInstant = () => true;
  holdFrames();
  zp.zoomAroundCenter(2);
  assert.equal(app.scale, 2, 'at the new zoom before any frame runs');
  app.zoomInstant = () => false;
  const seen = holdFrames();
  zp.zoomToFit();
  assert.equal(app.scale, 2, 'a glide has not moved before its first frame');
  assert.ok(seen.held.length > 0, 'it runs on animation frames');
});
