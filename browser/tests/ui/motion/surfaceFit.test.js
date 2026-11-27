// A forming surface cloud is cut where its surface no longer reaches (motion/surface/surfaces.js): a window
// that shrank mid-flight (a mini popup whose list settled shorter) gathered motes over the page under it.
// Its layout size counts, so a scale transform cuts nothing; a caller tracking its surface itself opts out.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDustPage, boxEl } from '../../helpers/dustRig.js';

const rect = (x, y, w, h) => ({ left: x, top: y, width: w, height: h, right: x + w, bottom: y + h, x, y });

test('a window that shrinks while its cloud forms cuts the cloud at its new size', async (t) => {
  const page = installDustPage(t);
  const { surfaceDust } = await import('../../../js/ui/motion/surface/surfaces.js');
  let size = { w: 420, h: 560 };
  const el = boxEl(() => rect(100, 100, 420, 560));
  Object.defineProperty(el, 'offsetWidth', { get: () => size.w });
  Object.defineProperty(el, 'offsetHeight', { get: () => size.h });
  page.doc.body.appendChild(el);
  assert.ok(surfaceDust(el, { x: 120, y: 80 }, { ms: 400, gather: true }), 'the cloud flies');
  const host = el.__dustHost;
  page.frame();
  assert.equal(host.style.clipPath || '', '', 'nothing cut while the window keeps its size');
  size = { w: 420, h: 336 };
  page.frame();
  assert.equal(host.style.clipPath, 'inset(-10000px 0px 224px -10000px)', 'the 224px the window gave up');
});

test('a caller that tracks its surface itself keeps the cloud uncut and leaves no frame ticking', async (t) => {
  const page = installDustPage(t);
  const { surfaceDust } = await import('../../../js/ui/motion/surface/surfaces.js');
  const el = boxEl(() => rect(0, 0, 200, 40), { offsetWidth: 200, offsetHeight: 40 });
  page.doc.body.appendChild(el);
  assert.ok(surfaceDust(el, { x: 10, y: 10 }, { ms: 400, gather: true, fit: false }));
  assert.equal(page.pendingFrames(), 0);
});

test('a clip the caller set on a forming cloud survives a frame with no shrink', async (t) => {
  const page = installDustPage(t);
  const { surfaceDust } = await import('../../../js/ui/motion/surface/surfaces.js');
  let size = { w: 300, h: 44 };
  const el = boxEl(() => rect(20, 600, 300, 44));
  Object.defineProperty(el, 'offsetWidth', { get: () => size.w });
  Object.defineProperty(el, 'offsetHeight', { get: () => size.h });
  page.doc.body.appendChild(el);
  assert.ok(surfaceDust(el, { x: 0, y: 620 }, { ms: 400, gather: true }));
  const host = el.__dustHost;
  const own = 'inset(-4000px -4000px -4000px 340px)';   // a toast's cloud held right of a left-docked chat
  host.style.clipPath = own;
  page.frame();
  page.frame();
  assert.equal(host.style.clipPath, own, 'the loop lifts only a cut of its own');
  size = { w: 300, h: 30 };
  page.frame();
  assert.equal(host.style.clipPath, 'inset(-10000px 0px 14px -10000px)', 'a real shrink still cuts');
  size = { w: 300, h: 44 };
  page.frame();
  assert.equal(host.style.clipPath, own, 'and the caller\'s clip is back once the surface is whole again');
});
