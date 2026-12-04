import { test } from 'node:test';
import assert from 'node:assert';

// layout() transitively imports every ui component. Blank-image creation now lives
// inside the unified Open dialog (openImageModal) rather than its own modal, so these
// blank ids render there; the triggers (idle canvas + projects footer) still exist.
import { layout } from '../../js/ui/layout.js';

const markup = layout();
const count = needle => markup.split(needle).length - 1;

const NEW_IDS = [
  'idle-create-wrap', 'create-blank-btn',
  'blank-image-white', 'blank-image-black', 'blank-image-color', 'blank-image-width',
  'blank-image-height', 'blank-image-create', 'projects-blank-image',
];

test('each blank-image id appears exactly once', () => {
  for (const id of NEW_IDS) {
    assert.strictEqual(count(`id="${id}"`), 1, `id="${id}" should appear exactly once`);
  }
});

test('blank-image color picker defaults to white', () => {
  assert.ok(markup.includes('id="blank-image-color" value="#ffffff"'), 'white default');
});

test('size inputs carry the 1–8192 px bounds', () => {
  assert.ok(markup.includes('id="blank-image-width" min="1" max="8192"'), 'width bounds');
  assert.ok(markup.includes('id="blank-image-height" min="1" max="8192"'), 'height bounds');
});

test('no backticks or template interpolation leaked into markup', () => {
  assert.strictEqual(count('`'), 0, 'no backticks in markup');
  assert.strictEqual(count('${'), 0, 'no ${ in markup');
});

// A short canvas steps the card down rather than clipping it: whole, then its words alone, then gone, and the empty
// canvas paints no skin's rim round the 0×0 picture box (user report: a dot in the middle).
test('the idle card steps whole → compact → hidden, and the empty canvas wears no rim', async () => {
  const { readFileSync } = await import('node:fs');
  const css = (p) => readFileSync(new URL(`../../css/${p}`, import.meta.url), 'utf8');
  const card = css('components/blankImage.css');
  assert.match(card, /@container \(max-width: 176px\) or \(max-height: 125px\) \{\s*\.idle-create \.idle-create-btn \{ padding: 6px 14px; gap: 0; \}\s*\.idle-create \.idle-create-icon \{ display: none; \}/);
  assert.match(card, /@container \(max-width: 140px\) or \(max-height: 52px\) \{\s*\.idle-create \.idle-create-btn \{ visibility: hidden; \}/);
  assert.match(css('layout/canvas/frame.css'), /:root body\.canvas-empty \.canvas-container \{ box-shadow: none; \}/);
});
