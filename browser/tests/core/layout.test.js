import { test } from 'node:test';
import assert from 'node:assert';
import { buildLayoutPayload, mergeLines, sanitizeLines, layoutTooLarge, LAYOUT_BYTES_MAX, wireCropRect, normalizeCropRect } from '../../js/core/layout.js';
import constants from '../../../common/config/constants.json' with { type: 'json' };

// ── mergeLines (concurrent co-edit conflict resolution) ──
test('mergeLines: unions distinct lines from both editors', () => {
  const a = { points: [{ x: 0, y: 0 }], color: '#f00' };  // server-only
  const shared = { points: [{ x: 1, y: 1 }], color: '#0f0' };
  const b = { points: [{ x: 2, y: 2 }], color: '#00f' };  // local-only
  const merged = mergeLines([shared, a], [shared, b]);
  assert.equal(merged.length, 3);                 // shared not duplicated
  assert.deepEqual(merged, [shared, a, b]);        // server order first, then new local
});
test('mergeLines: identical sets dedupe to one copy', () => {
  const l = { points: [{ x: 0, y: 0 }], color: '#f00' };
  assert.deepEqual(mergeLines([l], [l]), [l]);
});
test('mergeLines: dedupes the same line regardless of property key order', () => {
  // A locally-authored line vs its server round-tripped twin (re-serialized key order).
  const local = { points: [{ x: 1, y: 2 }], color: '#f00', thickness: 2, pointSize: 4, style: 'solid', locked: false, fillColor: 'transparent' };
  const server = { color: '#f00', style: 'solid', thickness: 2, pointSize: 4, locked: false, fillColor: 'transparent', points: [{ x: 1, y: 2 }] };
  assert.equal(mergeLines([server], [local]).length, 1);   // must NOT duplicate
});
test('mergeLines: a missing field keys as the core default it stands for (core::lineDedupeKey)', () => {
  // The desktop and the codec fill a missing field with the core default, so a peer line that
  // spells the defaults out is the same line as one that leaves them off.
  const sparse = { points: [{ x: 1, y: 2 }] };
  const full = { points: [{ x: 1, y: 2 }], color: '#FFFF00', thickness: 2, pointSize: 4, style: 'solid', locked: false, fillColor: 'transparent', pointColor: '' };
  assert.equal(mergeLines([full], [sparse]).length, 1);
  assert.equal(mergeLines([full], [{ ...sparse, color: '#f00' }]).length, 2);
});
test('mergeLines: points key at full precision, so lines a fraction of a pixel apart both stay', () => {
  const at = (x) => ({ points: [{ x, y: 7 }], color: '#f00' });
  assert.equal(mergeLines([at(123456.1)], [at(123456.2)]).length, 2);
  assert.equal(mergeLines([at(0.1 + 0.2)], [at(0.30000000000000004)]).length, 1);
});
test('mergeLines: a local line repeated locally joins once; the peer\'s own repeats are kept', () => {
  const l = { points: [{ x: 0, y: 0 }], color: '#f00' };
  assert.deepEqual(mergeLines([], [l, { ...l }]), [l]);
  assert.equal(mergeLines([l, { ...l }], []).length, 2);
});
test('mergeLines: handles empty / non-array inputs', () => {
  const l = { points: [], color: '#f00' };
  assert.deepEqual(mergeLines([], [l]), [l]);
  assert.deepEqual(mergeLines([l], []), [l]);
  assert.deepEqual(mergeLines(null, [l]), [l]);
  assert.deepEqual(mergeLines([l], null), [l]);
  assert.deepEqual(mergeLines(undefined, undefined), []);
});

// ── buildLayoutPayload ──────────────────────────────────────────
// Lines by reference, the dimensions, key order and bytes, and each optional field present only when
// given (falsy values kept, nulls dropped) are walked from common/fixtures/layout/payload.json
// (tests/config/formatFixtures.test.js); here the cropRect spellings the corpus does not hold.
test('buildLayoutPayload emits cropRect as {x,y,w,h} and reads no {width,height}', () => {
    const canon = buildLayoutPayload({ imageWidth: 10, imageHeight: 20, lines: [], cropRect: { x: 1, y: 2, w: 3, h: 4, width: 9, height: 9 } });
    assert.deepStrictEqual(canon.cropRect, { x: 1, y: 2, w: 3, h: 4 });
});

test('wireCropRect / normalizeCropRect: internal {width,height} ↔ wire {w,h}; the legacy wire spelling still reads, canonical winning', () => {
    assert.deepStrictEqual(wireCropRect({ x: 1, y: 2, width: 3, height: 4 }), { x: 1, y: 2, w: 3, h: 4 });
    assert.equal(wireCropRect(null), null);
    assert.deepStrictEqual(normalizeCropRect({ x: 1, y: 2, w: 3, h: 4 }), { x: 1, y: 2, width: 3, height: 4 });
    assert.deepStrictEqual(normalizeCropRect({ x: 1, y: 2, width: 3, height: 4 }), { x: 1, y: 2, width: 3, height: 4 });
    assert.deepStrictEqual(normalizeCropRect({ x: 1, y: 2, w: 3, h: 4, width: 9, height: 9 }), { x: 1, y: 2, width: 3, height: 4 });
    assert.equal(normalizeCropRect({ x: 1, y: 2, width: 'a', height: 4 }), null);
    // A legacy rect passed through re-emits in the canonical keys alone.
    assert.deepStrictEqual(buildLayoutPayload({ cropRect: { x: 1, y: 2, width: 3, height: 4 } }).cropRect, { x: 1, y: 2, w: 3, h: 4 });
});

// A plain state object identical to what Storage.#buildLayout resolves from the live app and viewport;
// order and values stay byte-identical, since the cross-tab / reopen round-trip reads it back.

test('sanitizeLines keeps every CSS colour form, the slash syntax included, and drops a resource load or an escape', () => {
  const pts = [{ x: 0, y: 0 }];
  for (const color of ['#ff0000', 'red', 'rgb(255, 0, 0)', 'rgb(255 0 0 / 50%)', 'hsl(120 50% 50% / .5)', 'oklch(0.7 0.1 200/0.4)']) {
    assert.equal(sanitizeLines([{ points: pts, color }])[0].color, color, color);
  }
  for (const color of ['url(//evil.example/x.svg#a)', 'URL(/x)', 'image-set(a.png 1x)', 'red;background:x', 'red" onload="x', '<b>']) {
    assert.ok(!('color' in sanitizeLines([{ points: pts, color }])[0]), color);
  }
});

test('sanitizeLines floors a line\'s thickness and point size at 0 and keeps every other value', () => {
  const pts = [{ x: 0, y: 0 }];
  const [neg, big, mid] = sanitizeLines([
    { points: pts, thickness: -4, pointSize: -3 },
    { points: pts, thickness: 99, pointSize: 1e9 },
    { points: pts, thickness: 0.5, pointSize: 0 },
  ]);
  assert.deepEqual([neg.thickness, neg.pointSize], [0, 0]);
  assert.deepEqual([big.thickness, big.pointSize], [99, 1e9], 'a stored layout comes back as written');
  assert.deepEqual([mid.thickness, mid.pointSize], [0.5, 0], 'a fraction and pointSize 0 (no points) are kept');
  assert.equal('pointSize' in sanitizeLines([{ points: pts, pointSize: 'x' }])[0], false);
});

test('sanitizeLines keeps a colour or style that is a CSS word and drops one that could leave an attribute', () => {
  const pts = [{ x: 0, y: 0 }, { x: 1, y: 1 }];
  const kept = { color: '#FF0000', pointColor: '', fillColor: 'rgba(0, 128, 255, 0.5)', style: 'dashed' };
  assert.deepEqual(sanitizeLines([{ points: pts, ...kept }])[0], { points: pts, ...kept, locked: false });
  for (const named of ['transparent', 'red', '#abc', '#11223344', 'hsl(120 50% 50%)']) {
    assert.equal(sanitizeLines([{ points: pts, color: named }])[0].color, named);
  }
  const hostile = ['"><img src=x onerror=alert(1)>', "red' onfocus='x", 'red;background:url(//x.test/a)', '<b>', 'a&b', 'x'.repeat(65)];
  for (const bad of hostile) {
    const line = sanitizeLines([{ points: pts, color: bad, pointColor: bad, fillColor: bad, style: bad }])[0];
    assert.deepEqual(line, { points: pts, locked: false }, bad);
  }
});

test('a layout file or clipboard text over LIMITS.layoutBytesMax is too large, measured in UTF-8 bytes', () => {
  assert.strictEqual(LAYOUT_BYTES_MAX, constants.LIMITS.layoutBytesMax);
  assert.strictEqual(layoutTooLarge({ size: LAYOUT_BYTES_MAX }), false);
  assert.strictEqual(layoutTooLarge({ size: LAYOUT_BYTES_MAX + 1 }), true);
  assert.strictEqual(layoutTooLarge('{"lines":[]}'), false);
  const third = Math.floor(LAYOUT_BYTES_MAX / 3) + 1;
  assert.strictEqual(layoutTooLarge('\u20ac'.repeat(third)), true, 'three bytes a character');
  assert.strictEqual(layoutTooLarge(null), false);
});
