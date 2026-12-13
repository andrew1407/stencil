// The worker end of every content script's storage access (src/background/handlers/pageStore.js):
// a content script reads and hears only the content-visible keys, never an LLM key or a server
// token, and a page's filter write is bounded to the popup's shape.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installChromeStub } from '../../helpers/chromeStub.js';
import { workerRespond } from '../../helpers/storeWorker.js';
import { CONTENT_KEYS, contentChanges, lockContentAreas, readContentKeys, watchPageStore } from '../../../src/background/handlers/pageStore.js';
import { LLM_SETTINGS_KEY } from '../../../src/llm/settings.js';
import { CONNECTIONS_KEY } from '../../../src/lib/connection/model.js';

const SECRETS = {
  [LLM_SETTINGS_KEY]: { provider: 'openai', apiKey: 'sk-secret', serverToken: 'srv-secret' },
  [CONNECTIONS_KEY]: [{ url: 'https://srv.example', token: 'admin-secret', credentialKind: 'admin' }],
};

test('no secret key is content-visible', () => {
  for (const area of ['local', 'sync']) {
    assert.equal(CONTENT_KEYS[area].includes(LLM_SETTINGS_KEY), false);
    assert.equal(CONTENT_KEYS[area].includes(CONNECTIONS_KEY), false);
  }
});

test('a read answers the content-visible keys asked for and leaves every secret out', async () => {
  const stub = installChromeStub({ local: { ...SECRETS, 'stencil-pinned': [1] }, sync: { highlightColor: '#111111' } });
  try {
    const keys = [LLM_SETTINGS_KEY, CONNECTIONS_KEY, 'stencil-pinned', 'highlightColor', 'apiKey', 7];
    assert.deepEqual(await readContentKeys(keys), { 'stencil-pinned': [1], highlightColor: '#111111' });
    const reply = await workerRespond()({ type: 'stencil-store-read', keys });
    assert.equal(reply.ok, true);
    assert.ok(!JSON.stringify(reply).includes('secret'));
    assert.deepEqual(await readContentKeys('stencil-pinned'), {});
  } finally { stub.restore(); }
});

test('a storage change is pushed to every tab with its secrets cut out', async () => {
  const stub = installChromeStub();
  const pushed = [];
  globalThis.chrome.tabs = {
    query: async () => [{ id: 1 }, { id: 2 }],
    sendMessage: (id, m) => { pushed.push([id, m]); return id === 2 ? Promise.reject(new Error('no receiver')) : Promise.resolve(); },
  };
  try {
    watchPageStore();
    const [listener] = stub.changedListeners;
    listener({ [LLM_SETTINGS_KEY]: { newValue: SECRETS[LLM_SETTINGS_KEY] } }, 'local');
    listener({ [CONNECTIONS_KEY]: { newValue: SECRETS[CONNECTIONS_KEY] } }, 'local');
    listener({ 'stencil-pinned': { newValue: [] } }, 'session');
    await new Promise((r) => setImmediate(r));
    assert.deepEqual(pushed, []);
    listener({ stencil_accent: { newValue: 'pink' }, [CONNECTIONS_KEY]: { newValue: [] } }, 'local');
    await new Promise((r) => setImmediate(r));
    const msg = { type: 'stencil-store-changed', area: 'local', changes: { stencil_accent: { newValue: 'pink' } } };
    assert.deepEqual(pushed, [[1, msg], [2, msg]]);
  } finally { stub.restore(); }
});

test('a tab hears its own site\'s pins and opened entries, never another site\'s', async () => {
  const stub = installChromeStub();
  const pushed = new Map();
  globalThis.chrome.tabs = {
    query: async () => [{ id: 1, url: 'https://a.example/gallery' }, { id: 2, url: 'https://b.example/' }, { id: 3 }],
    sendMessage: (id, m) => { pushed.set(id, m.changes); return Promise.resolve(); },
  };
  const pin = (site, source) => ({ site, source, name: 'n' });
  const opened = (resource, source) => ({ resource, source, name: 'n' });
  try {
    watchPageStore();
    stub.changedListeners.at(-1)({
      'stencil-pinned': { oldValue: [pin('https://b.example', 'old')], newValue: [pin('https://a.example', 'a1'), pin('https://b.example', 'b1'), null] },
      'stencil-opened': { newValue: [opened('https://a.example/p', 'a2'), opened('https://b.example/q', 'b2')] },
      stencil_accent: { newValue: 'pink' },
    }, 'local');
    await new Promise((r) => setImmediate(r));
    assert.deepEqual(pushed.get(1), {
      'stencil-pinned': { newValue: [pin('https://a.example', 'a1')] },
      'stencil-opened': { newValue: [opened('https://a.example/p', 'a2')] },
      stencil_accent: { newValue: 'pink' },
    });
    assert.ok(!JSON.stringify(pushed.get(1)).includes('b.example'));
    assert.deepEqual(pushed.get(2)['stencil-pinned'], { newValue: [pin('https://b.example', 'b1')] });
    assert.deepEqual([pushed.get(3)['stencil-pinned'], pushed.get(3)['stencil-opened']], [{ newValue: [] }, { newValue: [] }], 'a tab with no readable address hears none');
  } finally { stub.restore(); }
});

test('contentChanges keeps only the visible keys of a known area', () => {
  assert.equal(contentChanges({ editorUrl: { newValue: 'x' } }, 'local'), null);
  assert.deepEqual(contentChanges({ editorUrl: { newValue: 'x' }, shareUrl: {} }, 'sync'), { editorUrl: { newValue: 'x' } });
  assert.equal(contentChanges({ toString: {} }, 'toString'), null);
});

test('local and sync are locked to trusted contexts where Chrome offers it, and a refusal is harmless', async () => {
  const stub = installChromeStub();
  const calls = [];
  globalThis.chrome.storage.local.setAccessLevel = async (o) => { calls.push(['local', o]); };
  globalThis.chrome.storage.sync.setAccessLevel = async () => { throw new Error('unsupported'); };
  try {
    await lockContentAreas();
    assert.deepEqual(calls, [['local', { accessLevel: 'TRUSTED_CONTEXTS' }]]);
  } finally { stub.restore(); }
});

test('a page filter write keeps the popup\'s search and drops a non-object', async () => {
  const stub = installChromeStub({ local: { popupFilters: { search: 'q', regex: true, minW: 1 } } });
  try {
    const respond = workerRespond();
    await respond({ type: 'stencil-page-set-filters', filters: 'x' });
    await new Promise((r) => setImmediate(r));
    assert.equal(stub.sets.length, 0);
    await respond({ type: 'stencil-page-set-filters', filters: { minW: 4, search: 'evil' } });
    await new Promise((r) => setImmediate(r));
    const f = stub.peek().popupFilters;
    assert.equal(f.search, 'q');
    assert.equal(f.regex, true);
    assert.equal(f.minW, 4);
  } finally { stub.restore(); }
});
