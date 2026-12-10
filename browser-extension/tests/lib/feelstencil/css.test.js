// The feelstencil stylesheets (lib/feelstencil/*.css) against the browser's: every token is the browser's own on both
// faces, the studio's light is the browser's rule for rule, the tiles grow and light from the same values, and every
// rule is scoped to the skin but the light's own layer, which lib/feelstencil/sky.js adds only while it is worn.
import test from 'node:test';
import assert from 'node:assert/strict';
import { read, fold, decls, shared, selectors, EXTENSION_PAGE, BROWSER_PAGE } from '../../helpers/skinSheets.js';

const ours = read('src/lib/feelstencil/tokens.css');
const theirs = read('../browser/css/feelstencil/tokens.css');
const sheets = ['tokens', 'ground', 'chrome', 'windows', 'chat'].map((n) => read(`src/lib/feelstencil/${n}.css`)).join('\n');
const browser = ['tokens', 'ground', 'tiles', 'windows'].map((n) => read(`../browser/css/feelstencil/${n}.css`)).join('\n');
// The disabled tile's wash and ink the extension's keys read too, so they stay tokens here.
const KEPT = ['--disabled-bg', '--disabled-text'];
const BROWSER_ONLY = [...BROWSER_PAGE.filter((n) => !KEPT.includes(n)), '--fl-focus'];   // the editor's close key under the pointer
const S = ':root[data-skin="feelstencil"]';

test('every token of both faces is the browser\'s own', () => {
  for (const face of [S, `${S}[data-theme="dark"]`]) {
    const want = shared(decls(theirs, face), BROWSER_ONLY);
    assert.ok(Object.keys(want).length > 0, `browser ${face}`);
    assert.deepEqual(shared(decls(ours, face), EXTENSION_PAGE), want, face);
    assert.equal(decls(ours, face)['--yellow'], decls(theirs, face)['--warning'], face);
    assert.equal(decls(ours, face)['--ok'], decls(theirs, face)['--success'], face);
    assert.equal(decls(ours, face)['--bg'], decls(theirs, face)['--bg-page'], face);
  }
});

test('the studio\'s light is the browser\'s, rule for rule, and its ground on both faces', () => {
  const light = (css) => fold(css.replace(/\/\*[\s\S]*?\*\//g, ''))
    .match(/(:root\[data-theme="dark"\] )?\.fl-sky[^{]*\{[^}]*\}|@keyframes fl-[\w-]+ \{.*?\} \}/g);
  const want = light(read('../browser/css/feelstencil/ground.css'));
  assert.ok(want.length >= 8);
  for (const rule of want) assert.ok(fold(sheets).includes(rule), rule);
  const grounds = (css) => fold(css).match(/background: (linear|radial)-gradient\([^;]*fixed;/g);
  assert.deepEqual(grounds(read('src/lib/feelstencil/ground.css')), grounds(read('../browser/css/feelstencil/ground.css')));
});

test('the tiles, the hovered tile on its shadow, the chosen one in its frame, the menu row tile and the breathing orb are the browser\'s', () => {
  for (const shape of [
    'background: var(--fl-tile) !important;',
    'background-origin: border-box !important;',
    'background: var(--fl-tile-lit) !important;',
    'box-shadow: var(--fl-hover) !important;',
    'box-shadow: var(--fl-chosen) !important;',
    'box-shadow: var(--fl-chosen), var(--fl-hover) !important;',
    'transform: scale(1.1); position: relative; z-index: 2;',
    'text-transform: lowercase;',
    'background: var(--fl-row-pointed) !important;',
    'animation: fl-orb 2.2s ease-in-out infinite;',
  ]) {
    assert.ok(fold(browser).includes(shape), `browser: ${shape}`);
    assert.ok(fold(sheets).includes(shape), `extension: ${shape}`);
  }
  const orb = (css) => fold(css).match(/@keyframes fl-orb \{.*?\} \}/)?.[0];
  assert.equal(orb(sheets), orb(browser));
});

test('reduced motion stills the light and the mark', () => {
  assert.match(fold(read('src/lib/feelstencil/ground.css')), /@media \(prefers-reduced-motion: reduce\) \{ \.fl-sky > \* \{ animation: none; \}/);
  assert.match(fold(read('src/lib/feelstencil/chrome.css')),
    /reduce\) \{ :root\[data-skin="feelstencil"\] \.logo-wrap:hover \.logo \{ animation: none;/);
});

test('every rule is the skin\'s own: nothing but the light reaches a page without data-skin="feelstencil"', () => {
  for (const sel of selectors(sheets)) {
    if (/^(\.fl-sky|:root:not\(\[data-skin="feelstencil"\]\) \.fl-sky$|:root\[data-theme="dark"\] \.fl-sky-)/.test(sel)) continue;
    if (sel.startsWith('&')) continue;   // a nested rule, scoped by its parent
    assert.ok(sel.startsWith(S), sel);
  }
});
