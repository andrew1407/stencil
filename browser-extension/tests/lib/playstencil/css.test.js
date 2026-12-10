// The playstencil stylesheets (lib/playstencil/*.css) against the browser's: every token is the browser's own on all four
// faces, the sky is the browser's rule for rule, the glass keys and lit chosen things are drawn from the same values,
// and every rule is scoped to the skin but the sky's own layer, which lib/playstencil/sky.js adds only while it is worn.
import test from 'node:test';
import assert from 'node:assert/strict';
import { read, fold, decls, shared, selectors, EXTENSION_PAGE, BROWSER_PAGE } from '../../helpers/skinSheets.js';

const ours = read('src/lib/playstencil/tokens.css');
const theirs = read('../browser/css/playstencil/tokens.css');
const sheets = ['tokens', 'ground', 'chrome', 'windows', 'chat'].map((n) => read(`src/lib/playstencil/${n}.css`)).join('\n');
const browser = ['tokens', 'ground', 'tiles', 'windows'].map((n) => read(`../browser/css/playstencil/${n}.css`)).join('\n');
// The disabled wash and ink the extension's keys read too, so they stay tokens here.
const KEPT = ['--disabled-bg', '--disabled-text'];
const BROWSER_ONLY = [...BROWSER_PAGE.filter((n) => !KEPT.includes(n)), '--ps-swatch-drop', '--ps-swatch-edge'];   // no colour chip here
const S = ':root[data-skin="playstencil"]';
const FACES = [S, `${S}[data-theme="dark"]`, `${S}[data-ps-pale]:not([data-theme="dark"])`, `${S}[data-ps-pale][data-theme="dark"]`];

test('every token of all four faces is the browser\'s own', () => {
  for (const face of FACES) {
    const want = shared(decls(theirs, face), BROWSER_ONLY);
    assert.ok(Object.keys(want).length > 0, `browser ${face}`);
    assert.deepEqual(shared(decls(ours, face), EXTENSION_PAGE), want, face);
  }
  for (const face of [FACES[0], FACES[2]]) {
    assert.equal(decls(ours, face)['--yellow'], decls(theirs, face)['--warning'], face);
    assert.equal(decls(ours, face)['--ok'], decls(theirs, face)['--success'], face);
  }
});

test('the sky is the browser\'s, rule for rule', () => {
  const sky = (css) => fold(css.replace(/\/\*[\s\S]*?\*\//g, '')).match(/(:root\[data-theme="dark"\] )?\.ps-sky[^{]*\{[^}]*\}/g);
  const want = sky(read('../browser/css/playstencil/ground.css'));
  assert.ok(want.length >= 5);
  for (const rule of want) assert.ok(fold(sheets).includes(rule), rule);
});

test('the glass keys, the lit chosen things, the halo and the breathing mark are the browser\'s', () => {
  for (const shape of [
    'background: var(--ps-key) !important;',
    'border: 1px solid var(--ps-rule-hi) !important;',
    'background: var(--ps-key-hot) !important;',
    'box-shadow: var(--ps-rim), var(--ps-glow) !important;',
    'background: var(--ps-lit) !important;',
    'background: var(--ps-row-hot) !important;',
    'transform: scale(1.25);',
    'animation: ps-breathe 2.4s ease-in-out infinite;',
    'fill: currentColor; fill-opacity: 0.22;',
  ]) {
    assert.ok(fold(browser).includes(shape), `browser: ${shape}`);
    assert.ok(fold(sheets).includes(shape), `extension: ${shape}`);
  }
  const breathe = (css) => fold(css).match(/@keyframes ps-breathe \{.*?\} \}/)?.[0];
  assert.equal(breathe(sheets), breathe(browser));
});

test('reduced motion stills the mark (the wave paints one frame: wave.js)', () => {
  assert.match(fold(read('src/lib/playstencil/chrome.css')),
    /reduce\) \{ :root\[data-skin="playstencil"\] \.logo-wrap:hover \.logo \{ animation: none;/);
});

test('every rule is the skin\'s own: nothing but the sky reaches a page without data-skin="playstencil"', () => {
  for (const sel of selectors(sheets)) {
    if (sel.startsWith('.ps-sky') || sel.endsWith(' .ps-sky') || sel.endsWith(' .ps-sky-sheen')) continue;
    assert.ok(sel.startsWith(S), sel);
  }
});
