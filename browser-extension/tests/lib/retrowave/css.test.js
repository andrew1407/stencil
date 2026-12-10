// The retrowave stylesheets (lib/retrowave/*.css) against the browser's: every token is lit by the same formulas on
// both faces, the flicker plays the same keyframes, and every frame the lamps favour is a tube they can dim.
import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { FLICKER_NAMES } from '../../../src/lib/retrowave/lamps.js';
import { FRAME_SELECTOR } from '../../../src/lib/retrowave/lampFrames.js';

const read = (rel) => readFileSync(new URL(rel, import.meta.url), 'utf8');
const ours = read('../../../src/lib/retrowave/tokens.css');
const theirs = read('../../../../browser/css/retrowave/tokens.css');
const sheets = ['tokens', 'chrome', 'windows'].map((n) => read(`../../../src/lib/retrowave/${n}.css`)).join('\n');

// Every `--x:` declaration of one `selector {` block, comments dropped and whitespace folded.
const decls = (css, selector) => {
  const at = css.indexOf(`${selector} {`);
  const body = css.slice(at, css.indexOf('\n}', at)).replace(/\/\*[\s\S]*?\*\//g, '').replace(/\s+/g, ' ');
  return Object.fromEntries([...body.matchAll(/(--[\w-]+):([^;]+);/g)].map(([, n, v]) => [n, v.trim()]));
};
// The names each page's own palette takes (lib/theme/palette.css here, the browser's theme.css there): re-pointed at
// the shared tokens, never shared themselves.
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

test('every token of both faces is the browser\'s own, formula for formula', () => {
  for (const face of [':root[data-skin="retrowave"]', ':root[data-skin="retrowave"][data-theme="light"]']) {
    const want = shared(decls(theirs, face), BROWSER_PAGE);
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
