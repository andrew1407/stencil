// The plain SHA-256 (core/sha256.js), the digest a page without crypto.subtle pairs by: equal to
// crypto.subtle's on the FIPS vectors and on every length around the 64-byte block's padding edges,
// for an ArrayBuffer and a view into a larger one alike; and the async one uses crypto.subtle where it can.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { sha256, sha256Plain } from '../../js/core/sha256.js';

const hex = (b) => [...b].map((x) => x.toString(16).padStart(2, '0')).join('');
const subtle = async (bytes) => new Uint8Array(await crypto.subtle.digest('SHA-256', bytes));

test('the FIPS 180-4 vectors', () => {
  const enc = (s) => new TextEncoder().encode(s);
  assert.equal(hex(sha256Plain(enc(''))), 'e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855');
  assert.equal(hex(sha256Plain(enc('abc'))), 'ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad');
  assert.equal(hex(sha256Plain(enc('abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq'))),
    '248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1');
});

test('every length around the padding edges matches crypto.subtle, for a buffer and a view alike', async () => {
  const big = new Uint8Array(300);
  for (let i = 0; i < big.length; i++) big[i] = (i * 131 + 7) & 0xff;
  for (const n of [0, 1, 54, 55, 56, 57, 63, 64, 65, 119, 120, 127, 128, 129, 183, 184, 191, 192, 193, 250]) {
    const view = big.subarray(13, 13 + n);
    const copy = view.slice().buffer;
    const want = hex(await subtle(copy));
    assert.equal(hex(sha256Plain(view)), want, `view of ${n}`);
    assert.equal(hex(sha256Plain(copy)), want, `buffer of ${n}`);
  }
});

test('the async digest takes crypto.subtle where the page has it, and the plain one where it does not', async () => {
  const bytes = new TextEncoder().encode('pairing over http on a network address');
  const want = hex(await subtle(bytes));
  assert.equal(hex(await sha256(bytes)), want);
  const had = Object.getOwnPropertyDescriptor(globalThis, 'crypto');
  Object.defineProperty(globalThis, 'crypto', { value: { getRandomValues: crypto.getRandomValues.bind(crypto) }, configurable: true });
  try { assert.equal(hex(await sha256(bytes)), want); } finally { Object.defineProperty(globalThis, 'crypto', had); }
});
