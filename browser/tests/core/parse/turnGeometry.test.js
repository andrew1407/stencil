// The image turn against common/fixtures/geometry/turn.json, the corpus
// core/tests/geometry/turnGeometry.test.cpp walks too.
import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { normalizeDegrees, turnAbout, turnQuarter, turnMirror, turnSource, turnEdit, isTurned, rotateLineEdit } from '../../../js/core/parse/turnGeometry.js';

const corpus = JSON.parse(readFileSync(new URL('../../../../common/fixtures/geometry/turn.json', import.meta.url), 'utf8'));
const near = (a, b, what) => assert.ok(Math.abs(a - b) < 1e-6, `${what}: ${a} vs ${b}`);
const sameTurn = (a, b, what) => { for (const k of ['degrees', 'dx', 'dy']) near(a[k], b[k], `${what} ${k}`); };

test('turn corpus: normalize, compose about a pivot, quarter, mirror, source', () => {
  for (const [deg, want] of corpus.normalize) near(normalizeDegrees(deg), want, `normalize ${deg}`);
  corpus.about.forEach((c, i) => sameTurn(turnAbout(c.turn, c.degrees, c.pivot.x, c.pivot.y, c.w, c.h), c.expect, `about ${i}`));
  corpus.quarter.forEach((c, i) => sameTurn(turnQuarter(c.turn, c.clockwise), c.expect, `quarter ${i}`));
  corpus.mirror.forEach((c, i) => sameTurn(turnMirror(c.turn), c.expect, `mirror ${i}`));
  corpus.source.forEach((c, i) => {
    const s = turnSource(c.turn, c.x, c.y, c.w, c.h);
    near(s.x, c.expect.x, `source ${i} x`); near(s.y, c.expect.y, `source ${i} y`);
  });
});

test('turn corpus: an edit stops where a line point meets the edge, lines and turn together', () => {
  corpus.edit.forEach((c, i) => {
    const lines = [{ points: c.points.map((p) => ({ ...p })) }];
    const { applied, turn } = turnEdit(lines, c.turn, c.degrees, c.pivot.x, c.pivot.y, c.w, c.h);
    near(applied, c.expectDegrees, `edit ${i} degrees`);
    sameTurn(turn, c.expectTurn, `edit ${i}`);
    c.expectPoints.forEach((p, k) => { near(lines[0].points[k].x, p.x, `edit ${i} x`); near(lines[0].points[k].y, p.y, `edit ${i} y`); });
  });
});

test('a turn is none only when every part is', () => {
  assert.equal(isTurned({ degrees: 0, dx: 0, dy: 0 }), false);
  assert.equal(isTurned(null), false);
  assert.equal(isTurned({ degrees: 0, dx: 0, dy: 0.5 }), true);
  assert.equal(normalizeDegrees(Infinity), 0);
});

test('an edit about a non-finite pivot turns nothing', () => {
  const lines = [{ points: [{ x: 10, y: 10 }] }];
  const t = { degrees: 0, dx: 0, dy: 0 };
  assert.deepEqual(turnEdit(lines, t, 10, NaN, 5, 100, 80), { applied: 0, turn: t });
  assert.deepEqual(lines[0].points[0], { x: 10, y: 10 });
});

test('turn corpus: one line turns alone, about its centre when no pivot is given', () => {
  corpus.line.forEach((c, i) => {
    const points = c.points.map((p) => ({ ...p }));
    near(rotateLineEdit(points, c.degrees, c.pivot, c.w, c.h), c.expectDegrees, `line ${i} degrees`);
    c.expectPoints.forEach((p, k) => { near(points[k].x, p.x, `line ${i} x`); near(points[k].y, p.y, `line ${i} y`); });
  });
});
