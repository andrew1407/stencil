// The content-script registration pass (src/background/registrars.js): a worker wake whose
// registrations already match touches none of them, so no page loads into a gap with no bridge.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installChromeStub } from '../helpers/chromeStub.js';

const rig = (sync) => {
  const stub = installChromeStub({ sync });
  const store = new Map();
  const calls = [];
  chrome.tabs = { query: async () => [] };
  chrome.contextMenus = { update: () => {} };
  chrome.scripting = {
    getRegisteredContentScripts: async () => [...store.values()].map((s) => ({ world: 'ISOLATED', persistAcrossSessions: true, ...s })),
    registerContentScripts: async (list) => {
      for (const s of list) { if (store.has(s.id)) throw new Error('Duplicate script ID'); store.set(s.id, s); }
      calls.push(['register', ...list.map((s) => s.id)]);
    },
    updateContentScripts: async (list) => { for (const s of list) store.set(s.id, s); calls.push(['update', ...list.map((s) => s.id)]); },
    unregisterContentScripts: async ({ ids }) => { for (const id of ids) store.delete(id); calls.push(['unregister', ...ids]); },
    executeScript: async () => [],
  };
  return { stub, store, calls };
};

test('a second pass over matching registrations changes nothing', async () => {
  const { stub, store, calls } = rig({ editorUrl: 'https://editor.example/', exposeWindowStencil: true });
  try {
    const { setUpScripts } = await import('../../src/background/registrars.js');
    await setUpScripts({ inject: [] });
    assert.deepEqual([...store.keys()].sort(),
      ['stencil-editor-api-main', 'stencil-editor-bridge', 'stencil-page-bridge', 'stencil-page-main']);
    calls.length = 0;
    await setUpScripts({ inject: [] });
    assert.deepEqual(calls, []);
  } finally { stub.restore(); }
});

test('a changed editor URL updates the bridge in place; a set turned off is unregistered', async () => {
  const { stub, store, calls } = rig({ editorUrl: 'https://editor.example/', exposeWindowStencil: true });
  try {
    const { setUpScripts } = await import('../../src/background/registrars.js');
    await setUpScripts({ inject: [] });
    chrome.storage.sync.get = async (defaults) => ({ ...defaults, editorUrl: 'https://other.example/', exposeWindowStencil: false });
    calls.length = 0;
    await setUpScripts({ inject: [] });
    assert.deepEqual(store.get('stencil-editor-bridge').matches, ['https://other.example/*']);
    assert.ok(calls.some(([k, id]) => k === 'update' && id === 'stencil-editor-bridge'));
    assert.ok(!calls.some(([k]) => k === 'register'));
    assert.ok(!store.has('stencil-page-bridge') && !store.has('stencil-page-main'));
  } finally { stub.restore(); }
});
