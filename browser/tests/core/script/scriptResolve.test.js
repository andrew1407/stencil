// What the shared corpus (common/fixtures/script/cases.txt, walked by tests/core/scriptFixtures.test.js
// and its C++ twin) does not reach: the hex-colour word test itself and the resolve step that turns a
// parsed shape or crop into points and edges against a live image size.
import test from 'node:test';
import assert from 'node:assert/strict';

import { parseScript, resolveShape, cropSpecOf } from '../../../js/core/script.js';
import { isHexColorWord } from '../../../js/core/script/lexer.js';

test("lexer: '#' opens a comment unless the token is a hex colour", () => {
  const p = parseScript('@source a.png:\n  @filter #ccc # tail\n');
  assert.equal(p.hasErrors, false);
  assert.equal(p.ops.length, 2);
  assert.equal(p.ops[1].strs[0], 'custom');
  assert.equal(p.ops[1].strs[1], '#ccc');
  assert.equal(isHexColorWord('#aabbccdd'), true);
  assert.equal(isHexColorWord('#ggg'), false);
  assert.equal(isHexColorWord('#ccccc'), false);
});

test('a rect is a locked line; two corners become four points on resolve', () => {
  const p = parseScript('@source a.png:\n  @rect (10,10) (100,80)\n');
  assert.equal(p.hasErrors, false);
  assert.equal(p.ops[1].kind, 'rect');
  assert.equal(p.ops[1].nums[2], 1);
  const { points } = resolveShape(p.ops[1], { width: 200, height: 100 });
  assert.deepEqual(points, [
    { x: 10, y: 10 }, { x: 100, y: 10 }, { x: 100, y: 80 }, { x: 10, y: 80 },
  ]);
});

test('a negative united length measures from the far edge', () => {
  const p = parseScript('@source a.png:\n  @line (0,0) (-10%, -20%)\n');
  const { points } = resolveShape(p.ops[1], { width: 200, height: 100 });
  assert.equal(points[1].x, 180);
  assert.equal(points[1].y, 80);
});

test('crop resolves against the live image size', () => {
  const p = parseScript('@source a.png:\n  @crop 10%\n');
  assert.deepEqual(cropSpecOf(p.ops[1]), { x1: '10%', x2: '-10%', y1: '10%', y2: '-10%' });
});
