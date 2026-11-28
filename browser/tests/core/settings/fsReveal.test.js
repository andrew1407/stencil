// Visuals ▸ Reveal panels at the edges (js/core/settings/fsReveal.js): on by default, off stored under its own key,
// every change heard once, and storage refusing it keeps this session's choice.
import test from 'node:test';
import assert from 'node:assert/strict';

const store = new Map();
globalThis.localStorage = { getItem: (k) => store.get(k) ?? null, setItem: (k, v) => store.set(k, String(v)), removeItem: (k) => store.delete(k) };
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
