// The connections list's remove: a trash button on each row and in the batch bar, as the projects modal's.
// Its CSS (the compact strip, the sibling row, the enabled-looking buttons) is in tests/ui/cssContracts/.
import { test } from 'node:test';
import assert from 'node:assert';
import { conn, openModal, rows, find, markup } from '../../helpers/connectModalRig.js';

test('the row disconnect is a trash button, like the projects modal’s remove', () => {
  const { list } = openModal([conn('http://plain:2', '')]);
  const disc = find(rows(list)[0], 'connect-disconnect');
  assert.ok(disc, 'every row can disconnect');
  assert.ok(disc.innerHTML.includes('ic-trash'), 'trash — this app’s remove glyph everywhere else');
  assert.ok(!disc.innerHTML.includes('ic-x'), 'the ✕ meant "close", not "forget this server"');
  assert.match(disc.dataset.title, /disconnect \(and forget\) this server/i, 'the tooltip says it forgets');
  assert.ok(disc.classList.contains('danger'), 'and it keeps the danger treatment');
});

test('the batch bar disconnects with the same trash; Deselect all is its only clear', () => {
  const bar = /<div class="connect-batch-bar"[\s\S]*?<\/div>/.exec(markup)?.[0] ?? '';
  const btn = (id) => new RegExp(`<button id="${id}"[\\s\\S]*?</button>`).exec(bar)?.[0] ?? '';
  const disc = btn('connect-batch-disconnect');
  assert.ok(disc.includes('ic-trash'), 'the row and the batch bar agree on the glyph');
  assert.ok(!disc.includes('ic-x'));
  assert.ok(disc.includes('class="danger'), 'still the danger colour');
  assert.strictEqual(btn('connect-batch-clear'), '',
    'no separate Clear — it did exactly what Deselect all does (user decision)');
  assert.ok(btn('connect-select-all').includes('ic-check'));
});
