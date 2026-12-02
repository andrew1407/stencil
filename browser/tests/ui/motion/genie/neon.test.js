// Neon's flight (js/ui/motion/genie/neon.js, play.js): Sliding's geometry painted as laser beams out of the
// opener, a neon frame traced round the window and the picture lit behind a lightning seam; a close is the open
// played backwards, and at rest nothing but the picture is left.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createStubElement, installDom } from '../../../helpers/dom.js';
import { paintRecorder } from '../../../helpers/recordingCtx.js';

const frames = [];
const recorder = () => paintRecorder();
installDom({ createElement: (tag) => createStubElement(tag, tag === 'canvas' ? { getContext: () => recorder() } : {}) }, {
  innerWidth: 1000, innerHeight: 800, devicePixelRatio: 1,
  performance: { now: () => 0 },
  requestAnimationFrame: (fn) => frames.push(fn),
  cancelAnimationFrame: () => {},
});
const { neonRim, paintNeon, neonLook, neonColors, NEON_PAD_PX } = await import('../../../../js/ui/motion/genie/neon.js');
const { playGenie, neonPainter } = await import('../../../../js/ui/motion/genie/play.js');
const { setMotionOverride } = await import('../../../../js/ui/motion/motionPrefs.js');
const box = (left, top, width, height) => ({ left, top, width, height, right: left + width, bottom: top + height });
const WIN = box(100, 100, 400, 300);
const ICON = box(280, 600, 40, 20);
const look = { radius: 10, colors: [[124, 58, 237], [200, 60, 220]] };
const count = (ctx, k) => ctx.calls.filter((c) => c === k).length;
const SHOT = { width: 400, height: 300 };
// The picture's own draws; every other image is a flare stamped from its sprite.
const pictures = (ctx) => ctx.images.filter((img) => img === SHOT).length;

test('the rim is closed and starts mid-way along the edge facing the opener', () => {
  for (const [side, at] of [['down', [300, 400]], ['up', [300, 100]], ['left', [100, 250]], ['right', [500, 250]]]) {
    const rim = neonRim(WIN, side);
    assert.deepEqual(rim[0], at, side);
    assert.deepEqual(rim.at(-1), rim[0], `${side}: closed`);
  }
});

test('in the opener nothing shows; at rest only the picture, whole; mid-flight beams, frame and seam', () => {
  const gone = recorder();
  paintNeon(gone, SHOT, WIN, ICON, 'down', 1, look);
  assert.equal(count(gone, 'drawImage') + count(gone, 'stroke'), 0, 'still in the opener');
  const rest = recorder();
  paintNeon(rest, SHOT, WIN, ICON, 'down', 0, look);
  assert.equal(pictures(rest), 1, 'the picture, whole');
  assert.equal(count(rest, 'stroke'), 0, 'every line burnt out');
  const shooting = recorder();
  paintNeon(shooting, SHOT, WIN, ICON, 'down', 0.8, look);
  assert.ok(count(shooting, 'stroke') > 10, 'beams in flight');
  assert.equal(pictures(shooting), 0, 'before the picture lights');
  assert.ok(count(shooting, 'drawImage') > 0, 'the beams\' flares, stamped from sprites');
  const lighting = recorder();
  paintNeon(lighting, SHOT, WIN, ICON, 'down', 0.3, look);
  assert.equal(pictures(lighting), 1, 'part of the picture lit');
  assert.ok(count(lighting, 'stroke') > 0, 'behind its seam and frame');
});

test('the look is the accent, with hue neighbours; no layout to ask leaves the brand violet', () => {
  const l = neonLook({ createElement: () => { throw new Error('no dom'); } });
  assert.deepEqual(l.colors[0], [124, 58, 237]);
  assert.equal(l.colors.length, 4);
  assert.notDeepEqual(l.colors[1], l.colors[0]);
});

test('only Neon paints its frames, on a canvas padded for the glow', (t) => {
  t.after(() => setMotionOverride(null));
  setMotionOverride({ mode: 'slide' });
  assert.equal(neonPainter(), null, 'Sliding keeps its warp');
  setMotionOverride({ mode: 'neon' });
  assert.equal(neonPainter()?.pad, NEON_PAD_PX);
  playGenie({ width: 400, height: 300 }, WIN, ICON, { opening: true, ms: 500 });
  const canvas = globalThis.document.body.children.at(-1);
  assert.equal(canvas.style.left, `${WIN.left - NEON_PAD_PX}px`);
  frames.splice(0).forEach((fn) => fn(1000));
  assert.ok(!globalThis.document.body.children.includes(canvas), 'gone as it lands');
});

test('a modal opens 1.3× slower under Neon only; its close keeps pace', async (t) => {
  const { modalOpenMs, GENIE_OPEN_MS, NEON_MODAL_OPEN_PACE } = await import('../../../../js/ui/motion/genie/play.js');
  t.after(() => setMotionOverride(null));
  setMotionOverride({ mode: 'slide' });
  assert.equal(modalOpenMs(), GENIE_OPEN_MS);
  setMotionOverride({ mode: 'neon' });
  assert.equal(NEON_MODAL_OPEN_PACE, 1.3);
  assert.equal(modalOpenMs(), Math.round(GENIE_OPEN_MS * 1.3));
});

test('a neon light stays readable over its face, and a hueless accent gets tinted neighbours', () => {
  const [blackTube, ice, , lilac] = neonColors([0, 0, 0], true);
  assert.ok(Math.min(...blackTube) > 140, 'black lifts toward white on the dark face');
  assert.notDeepEqual(ice, blackTube);
  assert.notDeepEqual(lilac, ice, 'two different neighbours, not one grey');
  const [whiteTube] = neonColors([255, 255, 255], false);
  assert.ok(Math.max(...whiteTube) < 160, 'white deepens toward black on the light face');
  assert.deepEqual(neonColors([124, 58, 237], true)[0], [124, 58, 237], 'a colour that already reads is kept');
});
