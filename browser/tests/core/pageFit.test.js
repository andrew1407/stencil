import { test } from 'node:test';
import assert from 'node:assert/strict';
import { pageFitDimensions, pageMapping, PAGE_FIT_MODES, PAGE_ANCHORS, normalizePageFit } from '../../js/core/parse/pageFit.js';
import { pixelToPageCoords, getPageDimensions } from '../../js/core/parse/pageMetrics.js';

const close = (a, b) => assert.ok(Math.abs(a - b) < 1e-9, `${a} ≈ ${b}`);
const app = (over) => ({ pageSize: 'A3', customPageWidth: 21, customPageHeight: 29.7, canvas: { width: 100, height: 100 },
  allowFormulas: false, pageFit: 'crop', pageAnchor: 'center', ...over });

test('the tables list five modes and nine anchors; unknown falls back to crop', () => {
  assert.deepEqual(PAGE_FIT_MODES, ['crop', 'fitPortrait', 'fitLandscape', 'placePortrait', 'placeLandscape']);
  assert.equal(PAGE_ANCHORS.length, 9);
  assert.equal(normalizePageFit('bogus'), 'crop');
});

test('crop keeps the image-led orientation; fit and place force theirs', () => {
  assert.deepEqual(pageFitDimensions('A3', 200, 100, 0, 0, 'crop'), { width: 42, height: 29.7 });
  assert.deepEqual(pageFitDimensions('A3', 200, 100, 0, 0, 'fitPortrait'), { width: 29.7, height: 42 });
  assert.deepEqual(pageFitDimensions('A3', 100, 200, 0, 0, 'placeLandscape'), { width: 42, height: 29.7 });
  assert.deepEqual(pageFitDimensions('custom', 200, 100, 30, 10, 'crop'), { width: 30, height: 10 });
});

test('fit stretches per axis: 120×141 reads as the whole A3 page', () => {
  const p = pixelToPageCoords(app({ pageFit: 'fitPortrait', canvas: { width: 120, height: 141 } }), 120, 141);
  close(p.x, 29.7);
  close(p.y, 42);
});

test('place keeps the aspect and sits at its anchor (origin stays top-left)', () => {
  const m = pageMapping({ width: 29.7, height: 42 }, 100, 100, 'placePortrait', 'center');
  close(m.sx, 0.297);
  close(m.oy, (42 - 29.7) / 2);
  const bl = pixelToPageCoords(app({ pageFit: 'placePortrait', pageAnchor: 'bottomLeft' }), 0, 100);
  close(bl.x, 0);
  close(bl.y, 42);
  const rc = pageMapping({ width: 29.7, height: 42 }, 10, 100, 'placePortrait', 'rightCenter');
  close(rc.ox + rc.sx * 10, 29.7);
});

test('crop is today\'s mapping, bit for bit', () => {
  const a = app({ canvas: { width: 300, height: 200 } });
  assert.deepEqual(getPageDimensions(a), { width: 42, height: 29.7 });
  assert.deepEqual(pixelToPageCoords(a, 150, 50), { x: (42 / 300) * 150, y: (29.7 / 200) * 50 });
});
