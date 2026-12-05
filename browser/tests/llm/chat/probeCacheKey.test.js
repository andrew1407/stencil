// The shared provider probe (js/llm/chat/probeCache.js) is keyed by the key too: a verdict
// reached without a key, or with another one, is never served once the key changes.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { cacheProbe, cachedProbe, forgetProbe } from '../../../js/llm/chat/probeCache.js';
import { setSessionKey, forgetSessionKey } from '../../../js/llm/sessionKey.js';
import { createMemoryStorage } from '../../helpers/memoryStorage.js';

test('a "no key" verdict is dropped the moment a key is entered, and a key change drops it again', (t) => {
  const had = Object.getOwnPropertyDescriptor(globalThis, 'sessionStorage');
  Object.defineProperty(globalThis, 'sessionStorage', { value: createMemoryStorage(), configurable: true });
  t.after(() => {
    forgetSessionKey(); forgetProbe();
    if (had) Object.defineProperty(globalThis, 'sessionStorage', had); else delete globalThis.sessionStorage;
  });
  const settings = { provider: 'anthropic', baseUrl: '', model: 'm', apiKey: '' };
  const noKey = { ok: false, reason: 'no key' };
  cacheProbe(settings, noKey);
  assert.equal(cachedProbe(settings), noKey);
  setSessionKey('sk-one');
  assert.equal(cachedProbe(settings), null);
  const good = { ok: true };
  cacheProbe(settings, good);
  assert.equal(cachedProbe(settings), good);
  setSessionKey('sk-two');
  assert.equal(cachedProbe(settings), null);
  const own = { provider: 'openai', baseUrl: 'https://x', model: 'm', apiKey: 'a' };
  cacheProbe(own, good);
  assert.equal(cachedProbe({ ...own, apiKey: 'b' }), null);
});
