// The creed stylesheets (lib/creed/*.css) against the browser's: every token is the browser's own on both faces, the
// sky's fog and motes move at the browser's pace, the keycaps and gold bars are drawn from the same values, and every
// rule is scoped to the skin but the sky's own layer, which lib/creed/sky.js adds only while creed is worn.
import test from 'node:test';
import assert from 'node:assert/strict';
import { read, fold, decls, shared, selectors, EXTENSION_PAGE, BROWSER_PAGE } from '../../helpers/skinSheets.js';

const ours = read('src/lib/creed/tokens.css');
const theirs = read('../browser/css/creed/tokens.css');
const ground = read('src/lib/creed/ground.css');
const sheets = ['tokens', 'ground', 'chrome', 'windows', 'chat'].map((n) => read(`src/lib/creed/${n}.css`)).join('\n');
const browser = ['tokens', 'ground', 'tiles', 'windows'].map((n) => read(`../browser/css/creed/${n}.css`)).join('\n');

test('every token of both faces is the browser\'s own', () => {
  for (const face of [':root[data-skin="creed"]', ':root[data-skin="creed"][data-theme="dark"]']) {
    const want = shared(decls(theirs, face), BROWSER_PAGE);
    assert.ok(Object.keys(want).length > 0, `browser ${face}`);
    assert.deepEqual(shared(decls(ours, face), EXTENSION_PAGE), want, face);
  }
  const page = decls(ours, ':root[data-skin="creed"]');
  assert.equal(page['--yellow'], decls(theirs, ':root[data-skin="creed"]')['--warning']);
  assert.equal(page['--ok'], decls(theirs, ':root[data-skin="creed"]')['--success']);
  assert.ok(fold(ours).includes(':root[data-skin="creed"][data-accent="aqua"] { --cr-src: #2563eb; --cr-turn: -60; }'), 'aqua seas as blue turned');
  assert.ok(!fold(ours).includes('[data-accent="blue"] { --cr-turn'), 'blue seas blue (user report)');
});

test('the sky is the browser\'s, rule for rule', () => {
  const sky = (css) => fold(css.replace(/\/\*[\s\S]*?\*\//g, '')).match(/\.cr-sky[^{]*\{[^}]*\}|@keyframes cr-[\w-]+ \{.*?\} \}/g);
  const want = sky(read('../browser/css/creed/ground.css'));
  assert.ok(want.length >= 8);
  for (const rule of want) assert.ok(fold(sheets).includes(rule), rule);
});

test('the keycaps, the gold bar and the haze are the browser\'s', () => {
  for (const shape of [
    'background: var(--cr-cap) !important;',
    'border: 1.5px solid var(--cr-rim) !important;',
    'background: var(--cr-cap-hot) !important;',
    'background: var(--cr-bar) !important;',
    'background: var(--cr-haze) !important;',
    'animation: cr-sync-breathe 2s ease-in-out infinite;',
  ]) {
    assert.ok(fold(browser).includes(shape), `browser: ${shape}`);
    assert.ok(fold(sheets).includes(shape), `extension: ${shape}`);
  }
});

test('reduced motion stills the sky and the mark', () => {
  assert.match(fold(ground), /@media \(prefers-reduced-motion: reduce\) \{ \.cr-sky > \* \{ animation: none !important; \}/);
  assert.match(fold(read('src/lib/creed/chrome.css')), /reduce\) \{ :root\[data-skin="creed"\] \.logo-wrap:hover \.logo \{ animation: none;/);
});

test('every rule is the skin\'s own: nothing but the sky reaches a page without data-skin="creed"', () => {
  for (const sel of selectors(sheets)) {
    if (sel.startsWith('.cr-sky') || sel === ':root:not([data-skin="creed"]) .cr-sky') continue;
    assert.ok(sel.startsWith(':root[data-skin="creed"]'), sel);
  }
});
