// The vice stylesheets (lib/vice/*.css) against the browser's: every token is the browser's own on both faces, and
// the signature shapes (the slanted green bar, its pink ring, the window's oblique rim, the card's trapezoid) are drawn
// from the same values, every rule scoped to the skin.
import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';

const read = (rel) => readFileSync(new URL(rel, import.meta.url), 'utf8');
const ours = read('../../../src/lib/vice/tokens.css');
const theirs = read('../../../../browser/css/vice/tokens.css');
const SHEETS = ['tokens', 'chrome', 'windows', 'chat'];
const sheets = SHEETS.map((n) => read(`../../../src/lib/vice/${n}.css`)).join('\n');
const browser = ['tokens', 'ground', 'tiles', 'windows', 'chat', 'glyphs'].map((n) => read(`../../../../browser/css/vice/${n}.css`)).join('\n');

// Every `--x:` declaration of one `selector {` block, comments dropped and whitespace folded.
const decls = (css, selector) => {
  const at = css.indexOf(`${selector} {`);
  const body = css.slice(at, css.indexOf('\n}', at)).replace(/\/\*[\s\S]*?\*\//g, '').replace(/\s+/g, ' ');
  return Object.fromEntries([...body.matchAll(/(--[\w-]+):([^;]+);/g)].map(([, n, v]) => [n, v.trim()]));
};
// The names each page's own palette takes (lib/theme/palette.css here, the browser's theme.css there).
const EXTENSION_PAGE = ['--bg', '--panel', '--panel-2', '--line', '--text', '--muted', '--btn-ink', '--yellow', '--ok',
  '--check-a', '--check-b', '--drag-accent'];
const BROWSER_PAGE = ['--bg-page', '--bg-container', '--bg-controls', '--bg-info', '--bg-coord-panel', '--bg-coord-table',
  '--bg-coord-even', '--bg-coord-hover', '--bg-coord-th', '--bg-tooltip', '--bg-tt-th', '--bg-tt-td', '--bg-sel-panel',
  '--bg-drop-hint', '--bg-keywords', '--border-main', '--border-canvas', '--border-coord', '--border-tooltip',
  '--border-sel', '--bg-sel-btn', '--bg-sel-btn-hov', '--text-sel-btn', '--border-hint', '--text-main', '--text-label',
  '--text-muted', '--section-title', '--settings-title', '--settings-label', '--text-info', '--text-coord-h3',
  '--text-sel-label', '--text-shortcut', '--text-key', '--text-empty', '--project-name-fg', '--project-name-shadow',
  '--text-tooltip', '--text-tt-header', '--input-bg', '--input-text', '--shadow', '--success', '--warning',
  '--disabled-bg', '--disabled-text', '--sb-track', '--resizer-grip', '--cell-hot'];
const shared = (all, page) => Object.fromEntries(Object.entries(all).filter(([n]) => !page.includes(n)));

test('every token of both faces is the browser\'s own', () => {
  for (const face of [':root[data-skin="vice"]', ':root[data-skin="vice"][data-theme="light"]']) {
    const want = shared(decls(theirs, face), BROWSER_PAGE);
    assert.ok(Object.keys(want).length > 0, `browser ${face}`);
    assert.deepEqual(shared(decls(ours, face), EXTENSION_PAGE), want, face);
  }
  const page = decls(ours, ':root[data-skin="vice"]');
  assert.equal(page['--yellow'], decls(theirs, ':root[data-skin="vice"]')['--warning']);
  assert.equal(page['--ok'], decls(theirs, ':root[data-skin="vice"]')['--success']);
});

test('the shapes are the browser\'s: the green bar, its pink ring, the help box and the window rim', () => {
  const fold = (s) => s.replace(/\s+/g, ' ');
  for (const shape of [
    'clip-path: var(--vc-slant-px);',
    'clip-path: polygon(7px 3px, 100% 0, calc(100% - 7px) 100%, 0 calc(100% - 3px), 7px 3px, 9px 5px, 2.5px calc(100% - 5px), calc(100% - 9px) calc(100% - 2px), calc(100% - 2.5px) 2px, 9px 5px);',
    'background: var(--vc-row-bar); clip-path: var(--vc-slant);',
    'background-image: var(--vc-frame), linear-gradient(var(--vc-veil-deep), var(--vc-veil-deep)), var(--vc-camo);',
    'background: rgba(8, 8, 10, 0.88) !important;',
    'text-shadow: 2px 2px 0 var(--vc-black), -5px 4px 0 color-mix(in srgb, var(--vc-black) 55%, transparent);',
    'transform: rotate(-6deg) scale(1.1);',
  ]) {
    assert.ok(fold(browser).includes(shape), `browser: ${shape}`);
    assert.ok(fold(sheets).includes(shape), `extension: ${shape}`);
  }
});

// A selector list split at its own commas, never at one inside :is() or :not().
const topLevel = (sel) => {
  const parts = [''];
  let depth = 0;
  for (const c of sel) {
    depth += c === '(' ? 1 : c === ')' ? -1 : 0;
    if (c === ',' && depth === 0) parts.push(''); else parts[parts.length - 1] += c;
  }
  return parts.map((s) => s.trim()).filter(Boolean);
};

test('every rule is the skin\'s own: nothing reaches a page without data-skin="vice"', () => {
  const css = sheets.replace(/\/\*[\s\S]*?\*\//g, '').replace(/@property[^;]+;/g, '');
  for (const [, sel] of css.matchAll(/([^{}]+)\{[^{}]*\}/g)) {
    for (const part of topLevel(sel)) {
      assert.ok(part.startsWith(':root[data-skin="vice"]'), part);
    }
  }
});
