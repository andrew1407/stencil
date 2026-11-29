// Parity for the page fit: the wasm pageFitDimensions / pageMapping against the JS references in
// js/core/parse/pageFit.js, every mode and anchor over portrait, landscape and empty canvases.
import { test, before } from 'node:test';
import assert from 'node:assert/strict';
import { existsSync } from 'node:fs';
import { fileURLToPath } from 'node:url';

import { core } from '../../js/core/abi/stencilCore.js';
import { PAGE_FIT_MODES, PAGE_ANCHORS, pageFitDimensionsJs, pageMappingJs } from '../../js/core/parse/pageFit.js';

const MODULE_BUILT = ['stencilCore.js', 'stencilCore.wasm'].every((f) => existsSync(fileURLToPath(new URL(`../../js/wasm/${f}`, import.meta.url))));
const wtest = MODULE_BUILT ? test : test.skip;

before(async () => {
  if (!MODULE_BUILT) return;
  assert.equal(await core.init(), true, 'wasm core must load in Node');
});

wtest('pageFitDimensions + pageMapping: wasm matches pageFit.js for every mode and anchor', () => {
  const dimsOp = core.op('pageFitDimensions');
  const mapOp = core.op('pageMapping');
  for (const fit of [...PAGE_FIT_MODES, 'bogus', 'PLACEportrait']) {
    for (const [cw, ch] of [[100, 200], [200, 100], [120, 141], [0, 10]]) {
      for (const name of ['A3', 'custom']) {
        const dims = dimsOp(name, cw, ch, 30, 10, fit);
        assert.deepStrictEqual(dims, pageFitDimensionsJs(name, cw, ch, 30, 10, fit), `${name}/${fit}/${cw}x${ch}`);
        for (const anchor of [...PAGE_ANCHORS, '', 'BOTTOMleft']) {
          const got = mapOp(dims, cw, ch, fit, anchor);
          const want = pageMappingJs(dims, cw, ch, fit, anchor);
          for (const k of ['sx', 'sy', 'ox', 'oy']) assert.ok(Math.abs(got[k] - want[k]) < 1e-12, `${fit}/${anchor}/${k}`);
        }
      }
    }
  }
});
