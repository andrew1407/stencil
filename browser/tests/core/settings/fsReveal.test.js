// Visuals ▸ Reveal panels at the edges (js/core/settings/fsReveal.js): on by default, off stored under its own key,
// every change heard once, and storage refusing it keeps this session's choice.
import test from 'node:test';
import assert from 'node:assert/strict';
import { installMemoryStorage } from '../../helpers/memoryStorage.js';

const store = installMemoryStorage()._map;
const { fsEdgeReveal, setFsEdgeReveal, onFsEdgeReveal, FS_REVEAL_KEY } = await import('../../../js/core/settings/fsReveal.js');

test('on by default; off is stored, on forgets the key; each change is heard once', () => {
  const heard = [];
  const off = onFsEdgeReveal((on) => heard.push(on));
  assert.equal(fsEdgeReveal(), true);
  setFsEdgeReveal(false);
  assert.equal(store.get(FS_REVEAL_KEY), 'off');
  assert.equal(fsEdgeReveal(), false);
  setFsEdgeReveal(false);
  setFsEdgeReveal(true);
  assert.equal(store.has(FS_REVEAL_KEY), false);
  assert.deepEqual(heard, [false, true], 'a repeat changes nothing and says nothing');
  off();
  setFsEdgeReveal(false);
  assert.deepEqual(heard, [false, true], 'the unsubscribe holds');
  setFsEdgeReveal(true);
});
