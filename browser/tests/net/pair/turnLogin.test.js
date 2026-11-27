// The TURN relay's login (contracts/pair §8): held in this tab's sessionStorage for the TTL and no
// longer, all three parts or none, and handed to RTCPeerConnection in its own fields, never a URL.
import { test, beforeEach } from 'node:test';
import assert from 'node:assert/strict';
import { readTurnLogin, setTurnLogin, forgetTurnLogin, TURN_LOGIN_TTL_MS, TURN_LOGIN_ITEM } from '../../../js/net/pair/rtc/turnLogin.js';
import { startOffer } from '../../../js/net/pair/rtc/link.js';

const memory = () => {
  const m = new Map();
  return { getItem: (k) => (m.has(k) ? m.get(k) : null), setItem: (k, v) => m.set(k, String(v)), removeItem: (k) => m.delete(k), m };
};
let session;
beforeEach(() => { session = memory(); globalThis.sessionStorage = session; globalThis.localStorage = memory(); });

const LOGIN = { url: 'turn:turn.example.org:3478', username: 'ann', credential: 's3cret' };

test('a login is held for the session TTL, then dropped', () => {
  const t0 = 1_000_000;
  assert.equal(setTurnLogin(LOGIN, t0), t0 + TURN_LOGIN_TTL_MS);
  assert.equal(readTurnLogin(t0 + 1).credential, 's3cret');
  assert.equal(readTurnLogin(t0 + TURN_LOGIN_TTL_MS + 1), null);
  assert.equal(session.m.has(TURN_LOGIN_ITEM), false, 'an expired login leaves nothing behind');
});

test('a login missing a part is not held, and forgetting drops it; localStorage never sees it', () => {
  assert.equal(setTurnLogin({ ...LOGIN, credential: '' }), 0);
  assert.equal(readTurnLogin(), null);
  setTurnLogin(LOGIN);
  forgetTurnLogin();
  assert.equal(readTurnLogin(), null);
  assert.equal(globalThis.localStorage.m.size, 0);
});

test('the relay reaches RTCPeerConnection with its login in its own fields', async () => {
  let config = null;
  class FakePc {
    constructor(c) { config = c; this.iceGatheringState = 'complete'; this.localDescription = { sdp: 'v=0' }; }
    createDataChannel() { return { readyState: 'connecting', addEventListener() {} }; }
    async createOffer() { return { type: 'offer', sdp: 'v=0' }; }
    async setLocalDescription() {}
    addEventListener() {}
    close() {}
  }
  const offer = await startOffer({ RTCPeerConnectionImpl: FakePc, stun: 'stun:stun.example.org', turn: LOGIN, openTimeoutMs: 10 });
  offer.cancel();
  assert.deepEqual(config.iceServers, [
    { urls: 'stun:stun.example.org' },
    { urls: 'turn:turn.example.org:3478', username: 'ann', credential: 's3cret' },
  ]);
});
