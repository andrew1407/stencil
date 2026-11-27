// core/randomId.js: n characters of a–z0–9 every one of them reachable, and bytes as lowercase hex.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { randomChars, randomHex } from '../../js/core/randomId.js';

test('randomChars gives exactly n of a–z0–9, every character reachable', () => {
  const seen = new Set();
  for (let i = 0; i < 200; i++) {
    const id = randomChars(16);
    assert.match(id, /^[a-z0-9]{16}$/);
    for (const c of id) seen.add(c);
  }
  assert.equal(seen.size, 36);
  assert.equal(randomChars(0), '');
});

test('randomHex gives two lowercase hex digits a byte', () => {
  assert.match(randomHex(16), /^[0-9a-f]{32}$/);
  assert.notEqual(randomHex(16), randomHex(16));
});
