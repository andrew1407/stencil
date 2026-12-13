import { test } from 'node:test';
import assert from 'node:assert';
import {
  isLandscapeOrientationJS, cropAspectJS, centeredCropJS, resizeCropFromCornerJS,
  moveCropClampedJS, scaleCropCenteredJS, swapCropOrientationJS, cropResizeScaleJS, cropChangeJS,
  scaleLinePoints, rotateCropRectQuarterJS, rotateLinePointsQuarter
} from '../../../js/core/parse/cropGeometry.js';

// A3 page in cm (aspect ≈ √2), matching core/tests/geometry/cropGeometry.test.cpp.
const A3W = 29.7;
const A3H = 42.0;
const approx = (a, b, eps = 1e-9) => assert.ok(Math.abs(a - b) <= eps, `${a} ≈ ${b}`);

test('isLandscapeOrientation is wider-than-tall', () => {
  assert.strictEqual(isLandscapeOrientationJS(200, 100), true);
  assert.strictEqual(isLandscapeOrientationJS(100, 200), false);
  assert.strictEqual(isLandscapeOrientationJS(100, 100), false);
});

test('cropAspect picks width/height for the orientation', () => {
  approx(cropAspectJS(A3W, A3H, false), 29.7 / 42.0);
  approx(cropAspectJS(A3W, A3H, true), 42.0 / 29.7);
  approx(cropAspectJS(A3H, A3W, true), 42.0 / 29.7); // page order ignored
  approx(cropAspectJS(0, 0, true), 1);
});

test('centeredCrop cuts surplus height of a tall portrait image (100x200 → 100x141)', () => {
  const r = centeredCropJS(100, 200, cropAspectJS(A3W, A3H, false));
  approx(r.width, 100);
  approx(r.height, 100 * 42.0 / 29.7);
  approx(r.x, 0);
  approx(r.y, (200 - r.height) / 2);
});

test('centeredCrop cuts surplus width of a wide landscape image (200x100 → 141x100)', () => {
  const r = centeredCropJS(200, 100, cropAspectJS(A3W, A3H, true));
  approx(r.height, 100);
  approx(r.width, 100 * 42.0 / 29.7);
  approx(r.y, 0);
  approx(r.x, (200 - r.width) / 2);
});

test('resizeCropFromCorner keeps aspect and anchors the opposite corner', () => {
  const aspect = cropAspectJS(A3W, A3H, false);
  const cur = { x: 0, y: 0, width: 100, height: 100 / aspect };
  const r = resizeCropFromCornerJS(cur, 2, 80, 999, aspect, 1000, 1000);
  approx(r.x, 0);
  approx(r.y, 0);
  approx(r.width / r.height, aspect);
});

test('resizeCropFromCorner clamps to image bounds', () => {
  const aspect = cropAspectJS(A3W, A3H, true);
  const cur = { x: 10, y: 10, width: 100, height: 100 / aspect };
  const r = resizeCropFromCornerJS(cur, 2, 5000, 5000, aspect, 200, 200);
  assert.ok(r.x + r.width <= 200 + 1e-9);
  assert.ok(r.y + r.height <= 200 + 1e-9);
  approx(r.width / r.height, aspect);
});

test('resizeCropFromCorner anchors a different corner (top-left drag)', () => {
  const cur = { x: 100, y: 100, width: 100, height: 100 };
  const r = resizeCropFromCornerJS(cur, 0, 150, 150, 1, 1000, 1000);
  approx(r.x + r.width, 200);
  approx(r.y + r.height, 200);
  approx(r.width, 50);
  approx(r.height, 50);
});

test('moveCropClamped keeps the rectangle inside the image', () => {
  const cur = { x: 10, y: 10, width: 100, height: 80 };
  approx(moveCropClampedJS(cur, 20, 30, 1000, 1000).x, 30);
  approx(moveCropClampedJS(cur, -999, -999, 1000, 1000).x, 0);
  approx(moveCropClampedJS(cur, -999, -999, 1000, 1000).y, 0);
  approx(moveCropClampedJS(cur, 9999, 0, 500, 500).x, 400);
});

test('cropResizeScale is the width ratio, guarded against zero', () => {
  approx(cropResizeScaleJS(100, 200), 2);
  approx(cropResizeScaleJS(200, 100), 0.5);
  approx(cropResizeScaleJS(0, 100), 1);
});

test('cropChange flags orientation flip vs reports the resize scale', () => {
  const portrait = { x: 0, y: 0, width: 100, height: 141 };
  const bigger = { x: 0, y: 0, width: 200, height: 282 };
  const landscape = { x: 0, y: 0, width: 141, height: 100 };

  const resized = cropChangeJS(portrait, bigger);
  assert.strictEqual(resized.orientationChanged, false);
  approx(resized.scale, 2);

  const flipped = cropChangeJS(portrait, landscape);
  assert.strictEqual(flipped.orientationChanged, true);
  approx(flipped.scale, 1);
});

test('scaleLinePoints multiplies every point in place', () => {
  const lines = [
    { points: [{ x: 10, y: 20 }, { x: 30, y: 40 }] },
    { points: [{ x: 1, y: 2 }] }
  ];
  scaleLinePoints(lines, 1.5);
  approx(lines[0].points[0].x, 15);
  approx(lines[0].points[0].y, 30);
  approx(lines[0].points[1].x, 45);
  approx(lines[1].points[0].x, 1.5);
  approx(lines[1].points[0].y, 3);
});

test('rotateCropRectQuarter turns the crop into the swapped-dimension image', () => {
  // 200x100 image, crop {10,20,80,40}. A right (CW) turn -> 100x200 space.
  const r = { x: 10, y: 20, width: 80, height: 40 };
  const cw = rotateCropRectQuarterJS(r, 200, 100, true);
  // CW: x' = imageH - (y+h), y' = x; dims swap.
  approx(cw.x, 100 - (20 + 40));
  approx(cw.y, 10);
  approx(cw.width, 40);
  approx(cw.height, 80);

  const ccw = rotateCropRectQuarterJS(r, 200, 100, false);
  approx(ccw.x, 20);
  approx(ccw.y, 200 - (10 + 80));
  approx(ccw.width, 40);
  approx(ccw.height, 80);
});

test('rotateCropRectQuarter round-trips (CW then CCW) back to the original rect', () => {
  const r = { x: 13, y: 7, width: 50, height: 30 };
  const W = 200, H = 100;
  const cw = rotateCropRectQuarterJS(r, W, H, true);         // now in H x W space
  const back = rotateCropRectQuarterJS(cw, H, W, false);     // back to W x H
  approx(back.x, r.x);
  approx(back.y, r.y);
  approx(back.width, r.width);
  approx(back.height, r.height);
});

test('rotateLinePointsQuarter turns crop-local points and round-trips', () => {
  const boxW = 80, boxH = 40;
  const mk = () => [{ points: [{ x: 0, y: 0 }, { x: 80, y: 0 }, { x: 80, y: 40 }] }];
  const cw = mk();
  rotateLinePointsQuarter(cw, boxW, boxH, true);  // box becomes 40 x 80
  // CW: (px,py) -> (boxH - py, px)
  approx(cw[0].points[0].x, 40); approx(cw[0].points[0].y, 0);
  approx(cw[0].points[1].x, 40); approx(cw[0].points[1].y, 80);
  approx(cw[0].points[2].x, 0);  approx(cw[0].points[2].y, 80);

  // round-trip: CW (boxW,boxH) then CCW in the swapped box (boxH,boxW) restores.
  const rt = mk();
  rotateLinePointsQuarter(rt, boxW, boxH, true);
  rotateLinePointsQuarter(rt, boxH, boxW, false);
  const orig = mk()[0].points;
  rt[0].points.forEach((p, i) => { approx(p.x, orig[i].x); approx(p.y, orig[i].y); });
});

test('scaleCropCentered: grows/shrinks about the centre, keeps aspect, clamps to bounds', () => {
  const cur = { x: 60, y: 60, width: 80, height: 80 };   // centre (100,100) in a 200x200 image
  const centre = r => ({ cx: r.x + r.width / 2, cy: r.y + r.height / 2 });

  // Grow 1.5×: centre unchanged, square aspect kept, still inside.
  const bigger = scaleCropCenteredJS(cur, 1.5, 1, 200, 200);
  approx(bigger.width, 120); approx(bigger.height, 120);
  approx(centre(bigger).cx, 100); approx(centre(bigger).cy, 100);

  // Shrink 0.5×: centre unchanged.
  const smaller = scaleCropCenteredJS(cur, 0.5, 1, 200, 200);
  approx(smaller.width, 40); approx(smaller.height, 40);
  approx(centre(smaller).cx, 100); approx(centre(smaller).cy, 100);

  // Over-grow: capped by the nearer edge (centre 100 → max half-extent 100 → width 200), stays in bounds.
  const capped = scaleCropCenteredJS(cur, 100, 1, 200, 200);
  approx(capped.width, 200); approx(capped.height, 200);
  assert.ok(capped.x >= -1e-9 && capped.y >= -1e-9 && capped.x + capped.width <= 200 + 1e-9);

  // Floor at minSize (default 16): can't shrink below it.
  const tiny = scaleCropCenteredJS(cur, 0.0001, 1, 200, 200);
  approx(tiny.width, 16); approx(tiny.height, 16);
});

test('swapCropOrientation: carries the user\'s own framing across the flip', () => {
  // A rect that fits either way around just swaps its dimensions in place.
  const cur = { x: 100, y: 40, width: 80, height: 160 };   // centre (140,120), 400x400 image
  const swapped = swapCropOrientationJS(cur, 2.0, 400, 400);   // 2:1, was 0.5:1
  approx(swapped.width, 160); approx(swapped.height, 80);
  approx(swapped.x + swapped.width / 2, 140); approx(swapped.y + swapped.height / 2, 120);

  // A swap that would spill past an edge shrinks about the same centre — same landing
  // spot as a fresh centeredCrop at the new aspect (the full-image case is exact).
  const full = centeredCropJS(2880, 2037, 42.0 / 29.7);
  const flipped = swapCropOrientationJS(full, 29.7 / 42.0, 2880, 2037);
  const want = centeredCropJS(2880, 2037, 29.7 / 42.0);
  approx(flipped.width, want.width); approx(flipped.height, want.height);
  approx(flipped.x, want.x); approx(flipped.y, want.y);

  // No rect yet falls back to a fresh centeredCrop.
  const fresh = swapCropOrientationJS({ x: 0, y: 0, width: 0, height: 0 }, 1, 200, 100);
  const freshWant = centeredCropJS(200, 100, 1);
  approx(fresh.width, freshWant.width); approx(fresh.height, freshWant.height);
});
