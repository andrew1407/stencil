// js/ui/pageFit/icons.js — one glyph per page-fit mode and anchor, in the geometry the desktop
// paints too. The CSS that plays each on hover (css/animations/pageFit.css) is rows in
// tests/ui/cssContracts/layout.test.js.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import {
  PAGE_FIT_ICONS, PAGE_ANCHOR_ICONS, pageFitIcon, pageAnchorIcon, anchorSquare,
  CROP_DASH, cropDashPath, FIT_SHAFT_LEN, PAGE_RECTS,
} from '../../../js/ui/pageFit/icons.js';
import { PAGE_FIT_MODES, PAGE_ANCHORS } from '../../../js/core/parse/pageFit.js';

const rectOf = (svg, cls = '') => [...svg.matchAll(/<rect([^>]*)\/>/g)].map((m) => m[1])
  .filter((a) => (cls ? a.includes(`class="${cls}"`) : !a.includes('class=')))
  .map((a) => Object.fromEntries(['x', 'y', 'width', 'height'].map((k) => [k, Number(new RegExp(` ${k}="([^"]+)"`).exec(a)[1])])));

test('every mode and every anchor has a 16-unit glyph, and only they do', () => {
  assert.deepEqual(Object.keys(PAGE_FIT_ICONS), [...PAGE_FIT_MODES]);
  assert.deepEqual(Object.keys(PAGE_ANCHOR_ICONS), [...PAGE_ANCHORS]);
  for (const svg of [...Object.values(PAGE_FIT_ICONS), ...Object.values(PAGE_ANCHOR_ICONS)]) {
    assert.match(svg, /^<svg class="pf-icon [^"]+" viewBox="0 0 16 16" width="16" height="16" aria-hidden="true"/);
    assert.match(svg, /stroke="currentColor" stroke-width="1\.6"/);
  }
  assert.equal(pageFitIcon('stretch'), '', 'a stale key shows nothing');
  assert.equal(pageAnchorIcon('middle'), '');
});

test('crop: the 10-unit square as eight dashes, an L on each corner, clockwise from the top-left', () => {
  const svg = pageFitIcon('crop');
  assert.equal((svg.match(/class="pf-dash"/g) || []).length, 8);
  assert.equal(cropDashPath(0), 'M3 4.5 L3 3 L4.5 3', 'it starts on the top-left corner');
  assert.equal(cropDashPath(1), 'M6.5 3 L9.5 3', 'centred on the top side');
  assert.equal(cropDashPath(2), 'M11.5 3 L13 3 L13 4.5', 'the top-right corner, as wide as the first');
  assert.equal(cropDashPath(7), 'M3 9.5 L3 6.5', 'the last climbs the left side');
  assert.match(svg, /style="--i:7"/, 'each dash carries its place in the draw');
  assert.equal(CROP_DASH, '3 2', 'four 10-unit sides of L, gap, dash, gap');
});

test('fit: the forced page, with two arrows out of the centre', () => {
  assert.deepEqual(PAGE_RECTS, { portrait: { x: 4, y: 1.5, w: 8, h: 13 }, landscape: { x: 1.5, y: 4, w: 13, h: 8 } });
  for (const [mode, r] of [['fitPortrait', PAGE_RECTS.portrait], ['fitLandscape', PAGE_RECTS.landscape]]) {
    const svg = pageFitIcon(mode);
    assert.deepEqual(rectOf(svg), [{ x: r.x, y: r.y, width: r.w, height: r.h }], mode);
    assert.ok(svg.includes('<path class="pf-shaft" d="M8 8 L5.5 10.5"'), 'toward the bottom-left');
    assert.ok(svg.includes('<path class="pf-shaft" d="M8 8 L10.5 5.5"'), 'toward the top-right');
    assert.equal((svg.match(/class="pf-head"/g) || []).length, 2);
  }
  assert.ok(Math.abs(Math.hypot(2.5, 2.5) - FIT_SHAFT_LEN) < 0.1, 'the dash is the shaft');
});

test('place: the forced page, with a solid 5-unit square at its centre', () => {
  for (const [mode, r] of [['placePortrait', PAGE_RECTS.portrait], ['placeLandscape', PAGE_RECTS.landscape]]) {
    const svg = pageFitIcon(mode);
    assert.deepEqual(rectOf(svg), [{ x: r.x, y: r.y, width: r.w, height: r.h }]);
    assert.deepEqual(rectOf(svg, 'pf-inner'), [{ x: 5.5, y: 5.5, width: 5, height: 5 }]);
    assert.ok(!svg.includes('stroke-dasharray'), 'the inner square is solid');
  }
});

test('anchors: a 12-unit frame, the 5-unit square at its anchor inset 1.5', () => {
  const at = { topLeft: [3.5, 3.5], topCenter: [5.5, 3.5], topRight: [7.5, 3.5], leftCenter: [3.5, 5.5],
    center: [5.5, 5.5], rightCenter: [7.5, 5.5], bottomLeft: [3.5, 7.5], bottomCenter: [5.5, 7.5], bottomRight: [7.5, 7.5] };
  for (const a of PAGE_ANCHORS) {
    const svg = pageAnchorIcon(a);
    assert.deepEqual(rectOf(svg), [{ x: 2, y: 2, width: 12, height: 12 }], a);
    assert.deepEqual(rectOf(svg, 'pf-inner'), [{ x: at[a][0], y: at[a][1], width: 5, height: 5 }], a);
    assert.deepEqual(anchorSquare(a), { x: at[a][0], y: at[a][1] });
  }
});
