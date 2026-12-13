// handoff.js — a launch payload longer than Chrome's URL cap crosses to the new tab over a
// BroadcastChannel; the fragment carries only the token. Offers are claimed once or evicted.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { launchUrlFor, offerHandoff, claimHandoff, pendingOffers, FRAGMENT_MAX } from '../../../js/core/launch/handoff.js';

const BASE = 'https://example.test/app/';
const payloadOf = (url) => JSON.parse(decodeURIComponent(url.slice(url.indexOf('#stencil=') + 9)));
const big = (extra = {}) => ({ dataUrl: 'data:image/png;base64,' + 'A'.repeat(FRAGMENT_MAX), name: 'big.png', ...extra });

test('a payload that fits rides the fragment itself and offers nothing', () => {
  const url = launchUrlFor(BASE, { dataUrl: 'data:image/png;base64,AAAA', name: 'a.png' });
  assert.equal(payloadOf(url).name, 'a.png');
  assert.equal(pendingOffers(), 0);
});

test('a payload past the cap opens a short URL and the new tab claims it whole, once', async () => {
  const payload = big({ incognito: true });
  const url = launchUrlFor(BASE, payload);
  assert.ok(url.length < 200, 'the URL carries a token, not the bytes');
  const { handoff, incognito, dataUrl } = payloadOf(url);
  assert.equal(incognito, true);
  assert.equal(dataUrl, undefined);
  assert.equal(pendingOffers(), 1);

  assert.deepEqual(await claimHandoff(handoff), payload);
  assert.equal(pendingOffers(), 0, 'a claimed offer is dropped');
  assert.equal(await claimHandoff(handoff, 50), null, 'a second claim gets nothing');
});

test('an unclaimed offer is evicted by its TTL', async () => {
  const token = offerHandoff(big(), 20);
  assert.equal(pendingOffers(), 1);
  await new Promise((r) => setTimeout(r, 40));
  assert.equal(pendingOffers(), 0);
  assert.equal(await claimHandoff(token, 50), null);
});

test('an unknown token times out to null', async () => {
  assert.equal(await claimHandoff('nope', 30), null);
  assert.equal(await claimHandoff('', 30), null);
});
