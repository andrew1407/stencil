// A drag wears the skin: the ghost (a copy on <body>, away from the toolbar a skin dresses through) carries its
// source's own face and glyph ink (js/ui/drag/look/wear.js), and the rim, glow and shards take the skin's drag pair
// (--drag-accent / --drag-shard): creed's are its golds, an unset pair falls back to the dust's as before.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { installDom, createStubElement } from '../../helpers/dom.js';

const doc = installDom({ createElement: (tag) => createStubElement(tag) });
const win = createStubElement('window');
Object.assign(globalThis, { window: win, innerWidth: 800, innerHeight: 600 });
doc.elementFromPoint = () => null;
globalThis.requestAnimationFrame = () => 0;
globalThis.cancelAnimationFrame = () => {};
globalThis.matchMedia = () => ({ matches: false });

const { setMotionOverride } = await import('../../../js/ui/motion/motionPrefs.js');
const { wireIconDrag } = await import('../../../js/ui/drag/iconDrag.js');
const { wearSourceLook, WEAR_MAX_NODES } = await import('../../../js/ui/drag/look/wear.js');
const { SHARD_PAIR, SHARD_PALETTE } = await import('../../../js/ui/drag/look/rimMotes.js');
const { paletteCss, DUST_PAIR } = await import('../../../js/ui/dust/grain.js');

const computed = new Map();
const getCs = (el) => { const v = computed.get(el) ?? {}; return { getPropertyValue: (p) => v[p] ?? '' }; };
const pointer = (x, y) => ({ pointerId: 1, isPrimary: true, button: 0, pointerType: 'mouse', clientX: x, clientY: y });

// The creed toolbar lens: its face and glyph come from `#controls-body` rules a body-level copy cannot match.
const lens = () => {
  const glyph = createStubElement('svg');
  computed.set(glyph, { color: 'rgb(227, 208, 122)', stroke: 'rgb(227, 208, 122)', filter: 'drop-shadow(gold 0 0 3px)' });
  const el = createStubElement('button', { getBoundingClientRect: () => ({ left: 100, top: 10, width: 38, height: 38 }),
    setPointerCapture() {}, querySelectorAll: () => [glyph],
    cloneNode: () => {
      const g = createStubElement('svg');
      computed.set(g, { color: 'rgb(255, 255, 255)', stroke: 'rgb(255, 255, 255)' });
      const copy = createStubElement('button', { querySelectorAll: () => [g] });
      copy.glyph = g;
      copy.classList = Object.assign(copy.classes, { remove: (...cs) => cs.forEach((c) => copy.classes.delete(c)),
        contains: (c) => copy.classes.has(c) });
      return copy;
    } });
  computed.set(el, { 'background-image': 'radial-gradient(circle, #2c3428, #0a1012)', 'border-top-left-radius': '50%',
    'border-top-color': 'rgb(255, 246, 210)', width: '38px', height: '38px', color: 'rgb(227, 208, 122)' });
  return el;
};

test('a toolbar ghost carries its source\'s face and its glyph\'s ink, over whatever the copy would match', async () => {
  globalThis.getComputedStyle = getCs;
  setMotionOverride({ mode: 'slide' });
  try {
    const el = lens();
    wireIconDrag(el, {});
    el.dispatch('pointerdown', pointer(110, 20));
    win.dispatch('pointermove', pointer(300, 300));
    const ghost = doc.body.children.find((n) => n.hasAttribute?.('data-drag-ghost'));
    assert.ok(ghost, 'a ghost rides the pointer');
    assert.equal(ghost.style['border-top-left-radius'], '50%', 'the lens stays round');
    assert.match(ghost.style['background-image'], /radial-gradient/, 'the lens face comes along');
    assert.match(ghost.glyph.style.color, /color-mix\(in srgb, var\(--drag-accent, var\(--accent\)\) 35%, white\)/,
      'lifted, the glyph burns as a hot core of the skin\'s drag accent');
    assert.match(ghost.glyph.style.filter, /drop-shadow\(0 0 2px var\(--drag-accent/, '…in the accent\'s glow');
    assert.match(ghost.style['background-color'], /color-mix\(in srgb, var\(--drag-accent, var\(--accent\)\) 24%/,
      'and its face takes the accent');
    assert.equal(ghost.glyph.style.stroke, 'rgb(227, 208, 122)');
    assert.equal(ghost.glyph.style.transition, 'none', 'no fade from the copy\'s own paint');
    assert.equal(ghost.style['box-shadow'], undefined, 'the rim stays the ghost\'s own');
    win.dispatch('pointerup', pointer(110, 20));
    await new Promise((r) => setTimeout(r, 0));
  } finally { setMotionOverride(null); delete globalThis.getComputedStyle; }
});

test('a ghost whose tree differs from its source, or is too big to copy, keeps its own paint', () => {
  const a = createStubElement('div', { querySelectorAll: () => [createStubElement('i')] });
  const b = createStubElement('div', { querySelectorAll: () => [] });
  assert.equal(wearSourceLook(b, a, getCs), false);
  const many = Array.from({ length: WEAR_MAX_NODES + 1 }, () => createStubElement('i'));
  const big = createStubElement('div', { querySelectorAll: () => many });
  assert.equal(wearSourceLook(big, big, getCs), false);
  assert.equal(wearSourceLook(b, a, null), false, 'no style engine, no copy');
});

const tokens = (file) => Object.fromEntries([...readFileSync(new URL(file, import.meta.url), 'utf8')
  .matchAll(/^\s*(--[\w-]+):\s*([^;]+);/gm)].map(([, k, v]) => [k, v.trim()]));

test('creed\'s drag rim, glow and shards are its golds', () => {
  const t = tokens('../../../css/creed/tokens.css');
  assert.equal(t['--drag-accent'], 'var(--cr-gold)');
  assert.equal(t['--drag-shard'], 'var(--cr-gold-hi)');
  assert.equal(t['--cr-gold'], '#e3d07a');
  assert.equal(t['--cr-gold-hi'], '#f6eebd');
  const css = readFileSync(new URL('../../../css/animations/icon/drag.css', import.meta.url), 'utf8');
  assert.match(css, /\.icon-drop-target \{ --drop-ring: var\(--drag-accent, var\(--accent\)\); \}/, 'the rim reads the pair');
});

test('the shards fly the skin\'s drag pair, falling back to the dust\'s', () => {
  assert.match(SHARD_PAIR[0], /^var\(--drag-accent, var\(--dust-accent, var\(--accent\)\)\)$/);
  assert.match(SHARD_PAIR[1], /^var\(--drag-shard, var\(--dust-accent-2, var\(--accent-2\)\)\)$/);
  assert.equal(SHARD_PAIR[0].includes(DUST_PAIR[0]) && SHARD_PAIR[1].includes(DUST_PAIR[1]), true);
  assert.equal(SHARD_PALETTE.length, paletteCss().length);
  assert.ok(SHARD_PALETTE[0].includes('--drag-accent') && SHARD_PALETTE[0].includes('--drag-shard'));
});

test('a skin\'s relative ring colour reaches the canvas resolved, not as a string a stroke drops', async () => {
  const { rimStyleOf } = await import('../../../js/ui/drag/look/rimLine.js');
  const target = createStubElement('button');
  globalThis.getComputedStyle = (el) => (el === target
    ? { getPropertyValue: (p) => (p === '--drop-ring' ? ' oklch(from #7c3aed 0.74 min(c * 1.1, 0.2) h)' : ''), borderTopLeftRadius: '6px' }
    : { color: 'rgb(170, 140, 250)' });
  try {
    assert.deepEqual(rimStyleOf(target), { colour: 'rgb(170, 140, 250)', radius: 6 });
  } finally { delete globalThis.getComputedStyle; }
});
