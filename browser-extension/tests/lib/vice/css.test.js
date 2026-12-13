// The vice stylesheets (lib/vice/*.css) against the browser's: every token is the browser's own on both faces, and
// the signature shapes (the slanted green bar, its pink ring, the window's oblique rim, the card's trapezoid) are drawn
// from the same values, every rule scoped to the skin.
import test from 'node:test';
import assert from 'node:assert/strict';
import { read, fold, decls, shared, topLevel, EXTENSION_PAGE, BROWSER_PAGE } from '../../helpers/skinSheets.js';

const ours = read('src/lib/vice/tokens.css');
const theirs = read('../browser/css/vice/tokens.css');
const sheets = ['tokens', 'chrome', 'windows', 'chat'].map((n) => read(`src/lib/vice/${n}.css`)).join('\n');
const browser = ['tokens', 'ground', 'tiles', 'windows', 'chat', 'glyphs'].map((n) => read(`../browser/css/vice/${n}.css`)).join('\n');
// The browser's page shadow is its own name too; the extension's pages cast none through a token.
const BROWSER_ONLY = [...BROWSER_PAGE, '--shadow'];

test('every token of both faces is the browser\'s own', () => {
  for (const face of [':root[data-skin="vice"]', ':root[data-skin="vice"][data-theme="light"]']) {
    const want = shared(decls(theirs, face), BROWSER_ONLY);
    assert.ok(Object.keys(want).length > 0, `browser ${face}`);
    assert.deepEqual(shared(decls(ours, face), EXTENSION_PAGE), want, face);
  }
  const page = decls(ours, ':root[data-skin="vice"]');
  assert.equal(page['--yellow'], decls(theirs, ':root[data-skin="vice"]')['--warning']);
  assert.equal(page['--ok'], decls(theirs, ':root[data-skin="vice"]')['--success']);
});

test('the shapes are the browser\'s: the green bar, its pink ring, the help box and the window rim', () => {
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

test('every rule is the skin\'s own: nothing reaches a page without data-skin="vice"', () => {
  const css = sheets.replace(/\/\*[\s\S]*?\*\//g, '').replace(/@property[^;]+;/g, '');
  for (const [, sel] of css.matchAll(/([^{}]+)\{[^{}]*\}/g)) {
    for (const part of topLevel(sel)) {
      assert.ok(part.startsWith(':root[data-skin="vice"]'), part);
    }
  }
});
