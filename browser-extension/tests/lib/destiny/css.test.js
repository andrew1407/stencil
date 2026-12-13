// The destiny stylesheets (lib/destiny/*.css) against the browser's: every token is the browser's own on both faces,
// the smoke drifts at the browser's pace under its vignette, the slots, frames and bars are drawn from the same values,
// and every rule is scoped to the skin.
import test from 'node:test';
import assert from 'node:assert/strict';
import { read, fold, decls, shared, selectors, EXTENSION_PAGE, BROWSER_PAGE } from '../../helpers/skinSheets.js';

const ours = read('src/lib/destiny/tokens.css');
const theirs = read('../browser/css/destiny/tokens.css');
const sheets = ['tokens', 'chrome', 'windows', 'chat'].map((n) => read(`src/lib/destiny/${n}.css`)).join('\n');
const browser = ['tokens', 'ground', 'tiles', 'windows'].map((n) => read(`../browser/css/destiny/${n}.css`)).join('\n');

test('every token of both faces is the browser\'s own', () => {
  for (const face of [':root[data-skin="destiny"]', ':root[data-skin="destiny"][data-theme="light"]']) {
    const want = shared(decls(theirs, face), BROWSER_PAGE);
    assert.ok(Object.keys(want).length > 0, `browser ${face}`);
    assert.deepEqual(shared(decls(ours, face), EXTENSION_PAGE), want, face);
  }
  const page = decls(ours, ':root[data-skin="destiny"]');
  assert.equal(page['--yellow'], decls(theirs, ':root[data-skin="destiny"]')['--warning']);
  assert.equal(page['--ok'], decls(theirs, ':root[data-skin="destiny"]')['--success']);
});

test('the smoke, the slots and the bars are the browser\'s', () => {
  for (const shape of [
    'background: var(--ds-smoke) 0 0 / 420px 420px;',
    'animation: ds-smoke-near 38s linear infinite;',
    'background: var(--ds-smoke) 0 0 / 760px 760px;',
    'animation: ds-smoke-far 64s linear infinite;',
    'to { transform: translate3d(420px, 0, 0); }',
    'to { transform: translate3d(760px, 0, 0); }',
    'radial-gradient(ellipse at 50% 40%, transparent 45%, var(--ds-vignette) 100%)',
    'background: var(--ds-slot-hot) !important;',
    'background: var(--ds-slot-burn) !important;',
    'background: var(--ds-bar) !important;',
    'animation: ds-orb-breathe 1.8s ease-in-out infinite;',
    'stroke-dasharray: none !important;',
  ]) {
    assert.ok(fold(browser).includes(shape), `browser: ${shape}`);
    assert.ok(fold(sheets).includes(shape), `extension: ${shape}`);
  }
});

test('reduced motion stills the smoke and the mark', () => {
  const still = fold(read('src/lib/destiny/chrome.css')).match(/@media \(prefers-reduced-motion: reduce\) \{[^@]*/g) ?? [];
  assert.ok(still.some((m) => m.includes('body::after { animation: none; }')), 'the smoke stands still');
  assert.ok(still.some((m) => m.includes('.logo-wrap:hover .logo { animation: none;')), 'the orb stops breathing');
});

test('every rule is the skin\'s own: nothing reaches a page without data-skin="destiny"', () => {
  for (const sel of selectors(sheets)) assert.ok(sel.startsWith(':root[data-skin="destiny"]'), sel);
});

// A sheet slides one tile right a loop, so it overhangs the left edge by the wider tile whatever the page's width
// (a 400 px popup's 60% is 240 px: the far sheet would slide clear of it).
test('the smoke sheets overhang the left edge by a whole far tile, as the browser\'s do', () => {
  for (const [name, css] of [['browser', browser], ['extension', sheets]]) {
    const far = Number(/@keyframes ds-smoke-far\s*\{[^}]*\}[^}]*translate3d\((\d+)px/.exec(css)[1]);
    const left = /body::after \{\s*content: ''; position: fixed; inset: -20% -10% -20% ([^;]+);/.exec(css)[1];
    assert.equal(left, `min(-60%, -${far}px)`, name);
  }
});
