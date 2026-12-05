// llm/openActions.js resolves a crop token as browser/js/core/settings/units.js resolveAxisPx
// does, minus the physical units it has no page metrics for: one set of vectors pins the two.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { translateOpenActions } from '../../src/llm/openActions.js';
import { resolveAxisPx } from '../../../browser/js/core/settings/units.js';

const W = 400, H = 300;
const TOKENS = ['10px', '0px', '250px', '25%', '100%', '-10%', '-30px', '.5%', '12.5px', '3/4px', '1/8%', '-1/4%'];

test('every unit-carrying px or % token lands where the editor\'s resolver puts it', () => {
  for (const tok of TOKENS) {
    const x1 = resolveAxisPx(tok, { lengthPx: W, pxPerCm: 1 });
    assert.notEqual(x1, null, tok);
    const { launch, warnings } = translateOpenActions([{ op: 'crop', spec: { x1: tok } }], { width: W, height: H });
    assert.deepEqual(warnings, [], tok);
    assert.equal(launch.crop.x, Math.round(Math.min(x1, W)), tok);
    assert.equal(launch.crop.w, Math.max(1, Math.round(Math.abs(W - x1))), tok);
  }
});

test('a physical unit is refused with a warning, never guessed', () => {
  for (const tok of ['2cm', '10mm', '1in']) {
    const { launch, warnings } = translateOpenActions([{ op: 'crop', spec: { x1: tok } }], { width: W, height: H });
    assert.equal(launch.crop, undefined, tok);
    assert.equal(warnings.length, 1, tok);
  }
});
