// Neon's incognito frame and badge (js/ui/canvas/incognitoBeam.js, js/ui/motion/control/revealNeon.js rimBox): the
// beam reveals the frame from 0 to the whole perimeter and erases it the same way, its dashes are the skin's own
// (the real parts, or an outline twin painting the same rect), and the badge's rim frames it whole, clear of its text.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { installMemoryStorage } from '../../helpers/memoryStorage.js';
import { paintRecorder } from '../../helpers/recordingCtx.js';
import { installDom, createStubElement } from '../../helpers/dom.js';

installMemoryStorage();
const beam = await import('../../../js/ui/canvas/incognitoBeam.js');
const { rimBox, RIM_GAP_PX } = await import('../../../js/ui/motion/control/revealNeon.js');
const { beamSpan, spanRects, frameLook, outlineTwin, paintBeam, incognitoBeam } = beam;
const read = (p) => readFileSync(new URL(`../../../${p}`, import.meta.url), 'utf8');

const W = 400, H = 300, P = 2 * (W + H);
const litLength = (rects) => rects.reduce((s, r) => s + Math.max(r.w, r.h), 0);

test('a show reveals the frame from nothing to the whole perimeter, growing every frame', () => {
  let last = -1;
  for (let i = 0; i <= 40; i++) {
    const [a, b] = beamSpan(true, i / 40);
    assert.equal(a, 0, 'it always starts at the top-left');
    assert.ok(b >= last, `frame ${i}: the lit length shrank`);
    last = b;
  }
  assert.equal(beamSpan(true, 0)[1], 0);
  assert.equal(beamSpan(true, 1)[1], 1);
  assert.equal(litLength(spanRects(W, H, 0, P, 1)), P, 'at the end every edge is lit');
});

test('a hide erases it from the same start to the end, shrinking every frame', () => {
  let last = 2;
  for (let i = 0; i <= 40; i++) {
    const [a, b] = beamSpan(false, i / 40);
    assert.equal(b, 1);
    assert.ok(1 - a <= last, `frame ${i}: the lit length grew`);
    last = 1 - a;
  }
  assert.deepEqual(spanRects(W, H, P, P), []);
});

test('the lit strips follow the perimeter clockwise from the top-left', () => {
  assert.deepEqual(spanRects(W, H, 0, 100, 12), [{ x: 0, y: 0, w: 100, h: 12 }]);
  assert.deepEqual(spanRects(W, H, 0, W + 50, 12),
    [{ x: 0, y: 0, w: W, h: 12 }, { x: W - 12, y: 0, w: 12, h: 50 }]);
  const bottom = spanRects(W, H, W + H, W + H + 100, 12);
  assert.deepEqual(bottom, [{ x: W - 100, y: H - 12, w: 100, h: 12 }], 'the bottom runs right to left');
  const erased = spanRects(W, H, 2 * W + H + 100, P, 12);
  assert.deepEqual(erased, [{ x: 0, y: 0, w: 12, h: H - 100 }], 'the left runs bottom to top');
});

// The settled frame each skin draws: its outline (vice, retrowave) or the .ig-edge parts (the rest).
const declared = (file, sel) => {
  const css = read(file), at = css.indexOf(sel);
  const block = css.slice(css.indexOf('{', at) + 1, css.indexOf('}', at));
  const m = block.match(/outline:\s*([\d.]+)px dashed ([^;]+);/), off = block.match(/outline-offset:\s*(-?[\d.]+)px/);
  return { outlineStyle: 'dashed', outlineWidth: `${m[1]}px`, outlineColor: m[2].trim(), outlineOffset: `${off[1]}px` };
};
const SKINS = {
  vice: declared('css/vice/ground.css', 'body.incognito-mode .canvas-section > .canvas-viewport'),
  retrowave: declared('css/retrowave/backdrop.css', 'body.incognito-mode .canvas-viewport'),
};
const fakeDoc = () => {
  const made = [];
  const node = (rect = null) => ({ style: {}, setAttribute() {}, appendChild(c) { made.push(c); },
    getBoundingClientRect: () => rect, clientLeft: 0, clientTop: 0 });
  const sec = node({ left: 10, top: 20, width: 900, height: 700 });
  const vp = node({ left: 30.5, top: 60, width: 500, height: 320 });
  vp.parentElement = sec;
  return { doc: { createElement: () => node() }, vp, made };
};

for (const [skin, settled] of Object.entries(SKINS)) {
  test(`${skin}: the beam's dashes are the settled outline's own — style, width, colour and rect alike`, () => {
    const { doc, vp, made } = fakeDoc();
    const look = frameLook(vp, () => settled);
    assert.equal(look.box, 'viewport');
    const twin = outlineTwin(doc, vp, look);
    assert.equal(made[0], twin, 'the twin stands beside the viewport, in its section');
    assert.equal(twin.style.outlineStyle, settled.outlineStyle);
    assert.equal(twin.style.outlineWidth, settled.outlineWidth);
    assert.equal(twin.style.outlineColor, settled.outlineColor);
    // The rect the outline is painted round: the box grown by its offset, on the twin and on the viewport alike.
    const grow = (left, width, off) => [left - off, width + 2 * off];
    const vb = vp.getBoundingClientRect(), off = parseFloat(settled.outlineOffset);
    const tLeft = parseFloat(twin.style.left) + 10, tW = parseFloat(twin.style.width), tOff = parseFloat(twin.style.outlineOffset);
    assert.deepEqual(grow(tLeft, tW, tOff), grow(vb.left, vb.width, off));
    assert.ok(parseFloat(twin.style.outlineOffset) + parseFloat(settled.outlineWidth) <= 0, 'the line lies inside the masked box');
  });
}

test('every other skin\'s beam masks the real .ig-edge parts, standing whole under it', () => {
  const edge = { backgroundImage: 'repeating-linear-gradient(90deg, rgb(219, 39, 119) 0px, rgb(219, 39, 119) 9px, rgba(0, 0, 0, 0) 9px)', backgroundColor: 'rgba(0, 0, 0, 0)' };
  const vp = { querySelector: () => ({}) };
  const look = frameLook(vp, (el) => (el === vp ? { outlineStyle: 'none', outlineWidth: '0px' } : edge));
  assert.equal(look.box, 'frame');
  assert.equal(look.color, 'rgb(219, 39, 119)');
  // No second pattern over the frame, the parts spanning the edge: rows in tests/ui/cssContracts/canvas.test.js.
});

// Under Neon on a light-ready page, the beam masks the skin's own frame parts where the skin draws them, and twins
// the viewport's outline only where it draws that instead.
const beamPage = (outline) => {
  const doc = installDom({}, { requestAnimationFrame: () => 1, cancelAnimationFrame() {} });
  const made = [];
  doc.createElement = (tag) => {
    const el = createStubElement(tag, tag === 'canvas' ? { getContext: () => paintRecorder() } : {});
    made.push(el);
    return el;
  };
  doc.querySelectorAll = () => [];
  const box = { left: 0, top: 0, width: 400, height: 300 };
  const frame = createStubElement('div', { getBoundingClientRect: () => box, querySelectorAll: () => [] });
  const sec = createStubElement('section', { getBoundingClientRect: () => box, clientLeft: 0, clientTop: 0 });
  const vp = doc.register('canvas-viewport', createStubElement('div', { getBoundingClientRect: () => box, parentElement: sec,
    querySelector: (sel) => (outline ? null : sel === '.incognito-frame' || sel === '.ig-edge' ? frame : null) }));
  globalThis.getComputedStyle = (el) => (el === vp && outline
    ? { outlineStyle: 'dashed', outlineWidth: '3px', outlineColor: 'rgb(219, 39, 119)', outlineOffset: '0px' }
    : { outlineStyle: 'none', outlineWidth: '0px', backgroundColor: 'rgb(219, 39, 119)', backgroundImage: 'none' });
  const masked = (el) => el.style.getPropertyValue?.('mask-image') || el.style['mask-image'];
  return { doc, frame, made, masked, twins: () => made.filter((el) => el.className === 'ig-beam-frame') };
};

test('the beam masks the skin\'s own frame where it has one, and an outline twin only where it draws an outline', async () => {
  const { setMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');
  setMotionPrefs({ mode: 'neon' });
  try {
    const parts = beamPage(false);
    try {
      incognitoBeam(false);
      assert.equal(incognitoBeam(true), true, 'the beam plays');
      assert.deepEqual([parts.twins().length, !!parts.masked(parts.frame)], [0, true], 'the frame parts wear the mask, no twin');
    } finally { parts.doc.restore(); }
    const outlined = beamPage(true);
    try {
      incognitoBeam(false);
      incognitoBeam(true);
      const [twin] = outlined.twins();
      assert.ok(twin && outlined.masked(twin), 'the outline is twinned and the twin wears the mask');
    } finally { outlined.doc.restore(); }
  } finally { setMotionPrefs({ mode: 'none' }); delete globalThis.getComputedStyle; }
});

test('the beam strokes no dashes of its own: only its glowing trail and head', () => {
  const ctx = paintRecorder();
  paintBeam(ctx, { x: 16, y: 16 }, W, H, { inset: 1.5, width: 3 }, [219, 39, 119], true, 0.5);
  assert.ok(!ctx.calls.includes('setLineDash'));
  assert.ok(ctx.calls.includes('stroke'), 'the trail');
  assert.equal(paintRecorder().calls.length, 0);
  const done = paintRecorder();
  paintBeam(done, { x: 16, y: 16 }, W, H, { inset: 1.5, width: 3 }, [219, 39, 119], true, 1);
  assert.ok(!done.calls.includes('stroke'), 'nothing glows once it has landed');
});

test('the first state is only noted, and no beam plays outside Neon', () => {
  const body = { classList: { contains: () => false, add() {}, remove() {} } };
  const vp = { querySelector: () => null, getBoundingClientRect: () => ({ left: 0, top: 0, width: 200, height: 100 }) };
  const doc = { body, getElementById: () => vp };
  globalThis.getComputedStyle = () => ({ outlineStyle: 'none', outlineWidth: '0px' });
  assert.equal(incognitoBeam(false, doc), false);
  assert.equal(incognitoBeam(true, doc), false, 'the default motion is not Neon');
});

test('the badge\'s rim frames its whole box with clearance, though its slot is still sliding open', () => {
  const badge = { left: 400, top: 360, width: 200, height: 27 };
  for (const slot of [12, 90, 200]) {
    const r = rimBox(badge, { ...badge, width: slot }, true);
    assert.equal(r.left, badge.left - RIM_GAP_PX);
    assert.equal(r.top, badge.top - RIM_GAP_PX);
    assert.equal(r.left + r.width, badge.left + badge.width + RIM_GAP_PX, `slot ${slot}px: the rim cut into the text`);
    assert.equal(r.top + r.height, badge.top + badge.height + RIM_GAP_PX);
  }
  assert.ok(RIM_GAP_PX >= 3, 'the tube\'s bright layers stay off the glyphs');
  const slid = rimBox(badge, { ...badge, width: 90 }, false);
  assert.equal(slid.width, 90, 'a group that is not a badge still rims its sliding slot');
  // The status line asks for both: projects/window/infoIncognitoMotion.test.js, under Neon.
});
