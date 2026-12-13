// The genie flight's canvas (js/ui/motion/genie/flight.js): laid over the page where the flight spans, and, handed
// `follow`, moved with that element frame by frame, so a layout shifting the frame mid-flight (a toolbar re-wrapping
// above it) never leaves the picture over what lies above (user report).
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createStubElement, installDom } from '../../../helpers/dom.js';

const frames = [];
const ctx = new Proxy({}, { get: (t, k) => (k in t ? t[k] : () => {}), set: (t, k, v) => { t[k] = v; return true; } });
installDom({ createElement: (tag) => createStubElement(tag, tag === 'canvas' ? { getContext: () => ctx } : {}) }, {
  innerWidth: 1000, innerHeight: 800, devicePixelRatio: 1,
  performance: { now: () => 0 },
  requestAnimationFrame: (fn) => frames.push(fn),
  cancelAnimationFrame: () => {},
});
const { playGenie } = await import('../../../../js/ui/motion/genie/flight.js');
const box = (left, top, width, height) => ({ left, top, width, height, right: left + width, bottom: top + height });

test('with `follow`, the canvas translates by the element\'s drift on every frame; without it, never', () => {
  const shot = { width: 100, height: 100 };
  let frameTop = 400;
  const frame = { getBoundingClientRect: () => box(0, frameTop, 700, 300) };
  playGenie(shot, box(10, 410, 680, 280), box(300, 698, 80, 2), { opening: true, ms: 500, follow: frame });
  const canvas = globalThis.document.body.children.at(-1);
  assert.equal(canvas.tagName, 'CANVAS');
  frames.shift()(100);
  assert.equal(canvas.style.transform ?? '', '', 'still, while the frame stands: nothing is written');
  frameTop = 465;   // the toolbar above re-wrapped: the frame moved 65px down
  frames.shift()(200);
  assert.equal(canvas.style.transform, 'translate(0px, 65px)', 'the flight follows the frame');
  frameTop = 400;
  frames.shift()(300);
  assert.equal(canvas.style.transform, '', 'and comes back with it');
  frames.length = 0;
  playGenie(shot, box(10, 410, 680, 280), box(300, 698, 80, 2), { opening: true, ms: 500 });
  const plain = globalThis.document.body.children.at(-1);
  frameTop = 500;
  frames.shift()(100);
  assert.equal(plain.style.transform ?? '', '', 'a flight with nothing to follow stays where it was laid');
});

test('each frame reads the followed box and the live clip before it writes either style', () => {
  const log = [];
  let frameTop = 400;
  const frame = { getBoundingClientRect: () => { log.push('read follow'); return box(0, frameTop, 700, 300); } };
  const clip = { getBoundingClientRect: () => { log.push('read clip'); return box(0, frameTop, 700, 300); } };
  frames.length = 0;
  playGenie({ width: 100, height: 100 }, box(10, 410, 680, 280), box(300, 698, 80, 2),
    { opening: true, ms: 500, follow: frame, clip });
  const canvas = globalThis.document.body.children.at(-1);
  const style = canvas.style;
  canvas.style = new Proxy(style, { set: (t, k, v) => { if (k === 'transform' || k === 'clipPath') log.push(`write ${k}`); t[k] = v; return true; } });
  frameTop = 465;
  log.length = 0;
  frames.shift()(100);
  assert.deepEqual(log, ['read follow', 'read clip', 'write transform', 'write clipPath']);
});

test('a followed flight with no clip keeps its picture a viewport past the edge; a clipped or unfollowed one is cut to the viewport', () => {
  const shot = { width: 100, height: 100 };
  const frame = { getBoundingClientRect: () => box(0, 700, 700, 300) };
  const laid = (win, opts) => {
    playGenie(shot, win, box(300, 690, 80, 2), { opening: true, ms: 500, ...opts });
    const s = globalThis.document.body.children.at(-1).style;
    return { left: parseFloat(s.left), top: parseFloat(s.top), right: parseFloat(s.left) + parseFloat(s.width), bottom: parseFloat(s.top) + parseFloat(s.height) };
  };
  frames.length = 0;
  assert.ok(laid(box(10, 700, 680, 300), { follow: frame }).bottom >= 1000,
    'the list opening below the fold scrolls its picture in whole (user report: it flew cut, then jumped)');
  assert.equal(laid(box(10, 700, 680, 300), {}).bottom, 800);
  // A picture zoomed far past the view (a project reopened at its saved zoom): never a canvas the picture's size.
  const huge = box(-6000, -4000, 16000, 12000);
  assert.deepEqual(laid(huge, { follow: frame, clip: box(0, 100, 1000, 600) }), { left: 0, top: 0, right: 1000, bottom: 800 });
  assert.deepEqual(laid(huge, { follow: frame }), { left: -1000, top: -800, right: 2000, bottom: 1600 });
});

test('a flight handed no usable length runs its direction\'s tuned length and lands', () => {
  for (const [opts, lastFrame] of [[{ opening: true }, 560], [{ opening: false }, 480], [{ opening: false, ms: NaN }, 480]]) {
    frames.length = 0;
    let landed = 0;
    playGenie({ width: 100, height: 100 }, box(10, 410, 680, 280), box(300, 698, 80, 2), { ...opts, done: () => { landed += 1; } });
    frames.shift()(lastFrame - 1);
    assert.equal(landed, 0, 'still flying a millisecond short of its length');
    assert.equal(frames.length, 1, 'and asking for its next frame');
    frames.shift()(lastFrame);
    assert.equal(landed, 1, 'it lands at its length');
    assert.equal(frames.length, 0, 'and asks for no frame after');
  }
});

test('a cancelled flight lifts its canvas and drops its frame at once, lands once, and a second cancel does nothing', (t) => {
  frames.length = 0;
  const dropped = [];
  const keep = globalThis.cancelAnimationFrame;
  globalThis.cancelAnimationFrame = (id) => dropped.push(id);
  t.after(() => { globalThis.cancelAnimationFrame = keep; });
  let landed = 0;
  const cancel = playGenie({ width: 100, height: 100 }, box(10, 410, 680, 280), box(300, 698, 80, 2),
    { opening: false, ms: 500, done: () => { landed += 1; } });
  const canvas = globalThis.document.body.children.at(-1);
  frames.shift()(100);
  const pending = frames.length;   // the id requestAnimationFrame handed back for the next frame
  cancel();
  assert.deepEqual([globalThis.document.body.children.includes(canvas), dropped, landed], [false, [pending], 1]);
  cancel();
  assert.deepEqual([dropped.length, landed], [1, 1], 'over is over');
});
