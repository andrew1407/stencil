// The retrowave stylesheets (lib/retrowave/*.css) against the browser's: every token is lit by the same formulas on
// both faces, the flicker plays the same keyframes, and every frame the lamps favour is a tube they can dim.
import test from 'node:test';
import assert from 'node:assert/strict';
import { FLICKER_NAMES } from '../../../src/lib/retrowave/lamps.js';
import { FRAME_SELECTOR } from '../../../src/lib/retrowave/lampFrames.js';

import { read, decls, shared, EXTENSION_PAGE, BROWSER_PAGE } from '../../helpers/skinSheets.js';

const ours = read('src/lib/retrowave/tokens.css');
const theirs = read('../browser/css/retrowave/tokens.css');
const sheets = ['tokens', 'chrome', 'windows'].map((n) => read(`src/lib/retrowave/${n}.css`)).join('\n');
// The browser's page shadow is its own name too; the extension's pages cast none through a token.
const BROWSER_ONLY = [...BROWSER_PAGE, '--shadow'];

test('every token of both faces is the browser\'s own, formula for formula', () => {
  for (const face of [':root[data-skin="retrowave"]', ':root[data-skin="retrowave"][data-theme="light"]']) {
    const want = shared(decls(theirs, face), BROWSER_ONLY);
    assert.ok(['--rw-a', '--rw-b', '--rw-d', '--rw-glow-base'].every((n) => want[n]), `browser ${face} has the trio`);
    assert.deepEqual(shared(decls(ours, face), EXTENSION_PAGE), want, face);
  }
});

test('the flicker keyframes are the browser\'s, one per name the lamps pick', () => {
  for (const name of FLICKER_NAMES) {
    const block = (css) => css.slice(css.indexOf(`@keyframes ${name} {`), css.indexOf('\n}', css.indexOf(`@keyframes ${name} {`))).replace(/\s+/g, ' ');
    assert.ok(ours.includes(`@keyframes ${name} {`), name);
    assert.equal(block(ours), block(theirs), name);
  }
});

test('every frame the lamps favour is drawn by a rule that dims with --rw-on', () => {
  const lit = [...sheets.matchAll(/([^{}]+)\{([^}]*)\}/g)].filter(([, , body]) => body.includes('--rw-on')).map(([, sel]) => sel).join(' ');
  for (const frame of FRAME_SELECTOR.split(',').map((s) => s.trim())) assert.ok(lit.includes(frame), frame);
});
