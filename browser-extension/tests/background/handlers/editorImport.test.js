// EDITOR_IMPORT and the other editor-class channels behind the sender gate: a plain page is
// refused every one, an editor page imports only image bytes, and the panel's import lands.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installChromeStub } from '../../helpers/chromeStub.js';
import { editorModeHandlers } from '../../../src/background/handlers/editorMode.js';
import { SENDER_CLASS, senderAdmitted } from '../../../src/background/senderTrust.js';
import { MSG } from '../../../src/lib/messages.js';

const EXT = 'chrome-extension://abc/';
const EDITOR = 'http://localhost:5173/';
const EDITOR_PAGE = { url: EDITOR, tab: { id: 1, url: EDITOR } };
const PLAIN_PAGE = { url: 'https://evil.example/', tab: { id: 4, url: 'https://evil.example/' } };
const PANEL = { url: `${EXT}src/popup/popup.html` };

const install = ({ body, type }) => {
  const stub = installChromeStub({ sync: { editorUrl: EDITOR } });
  const toTab = [];
  globalThis.chrome.runtime.getURL = (p) => EXT + p;
  globalThis.chrome.tabs = {
    query: async () => [],
    get: async (id) => ({ id, url: EDITOR }),
    sendMessage: async (id, m) => { toTab.push(m); return { ok: true, projectId: 'p1', projectName: 'P' }; },
  };
  globalThis.chrome.scripting = { executeScript: async () => [] };
  globalThis.fetch = async () => new Response(body, { status: 200, headers: { 'content-type': type } });
  return { stub, toTab };
};
const ask = (type, sender, msg = {}) =>
  new Promise((resolve) => editorModeHandlers[type]({ type, ...msg }, sender, resolve));
const PNG = new Uint8Array([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]);
const importMsg = { tabId: 1, mode: 'new', image: { src: 'https://cdn.example/a.png' } };

test('a plain page is refused every editor-class channel', async () => {
  const { stub, toTab } = install({ body: PNG, type: 'image/png' });
  try {
    for (const [type, cls] of Object.entries(SENDER_CLASS)) {
      if (cls !== 'editor') continue;
      const res = await ask(type, PLAIN_PAGE, { tabId: 1, projectId: 'x', image: importMsg.image, mode: 'new' });
      assert.equal(res.ok, false, type);
      assert.match(res.error, /not allowed from a page/, type);
    }
    assert.deepEqual(toTab, []);
  } finally { stub.restore(); }
});

test('an editor page imports image bytes but never a non-image body', async () => {
  const html = install({ body: new TextEncoder().encode('<html>secret</html>'), type: 'text/html' });
  try {
    assert.equal((await ask(MSG.EDITOR_IMPORT, EDITOR_PAGE, importMsg)).ok, false);
    assert.deepEqual(html.toTab, []);
  } finally { html.stub.restore(); }
  const png = install({ body: PNG, type: 'image/png' });
  try {
    const res = await ask(MSG.EDITOR_IMPORT, EDITOR_PAGE, importMsg);
    assert.equal(res.ok, true, res.error);
    assert.equal(png.toTab[0].type, MSG.EDITOR_IMPORT);
    assert.match(png.toTab[0].payload.dataUrl, /^data:image\/png;base64,/);
  } finally { png.stub.restore(); }
});

test('the panel\'s import lands in the editor tab', async () => {
  const { stub, toTab } = install({ body: PNG, type: 'image/png' });
  try {
    const res = await ask(MSG.EDITOR_IMPORT, PANEL, importMsg);
    assert.deepEqual(res, { ok: true, tabId: 1, mode: 'new', projectId: 'p1', projectName: 'P' });
    assert.equal(toTab.length, 1);
  } finally { stub.restore(); }
});

test('every worker handler has a sender class, and extension-only ones refuse a page', async () => {
  const stub = installChromeStub();
  globalThis.chrome.runtime.getURL = (p) => EXT + p;
  globalThis.chrome.tabs = { onRemoved: { addListener() {} } };
  try {
    const at = (f) => import(`../../../src/background/handlers/${f}.js`);
    const { pageApiHandlers } = await at('pageApi');
    const { dropZoneHandlers } = await at('dropZones');
    const { ctxProbeHandlers } = await at('ctxProbe');
    const { storeWriteHandlers } = await at('storeWrites');
    const handled = Object.keys({ ...pageApiHandlers, ...dropZoneHandlers, ...ctxProbeHandlers, ...editorModeHandlers, ...storeWriteHandlers });
    assert.deepEqual(handled.filter((t) => !Object.hasOwn(SENDER_CLASS, t)), []);
    for (const t of [MSG.DROPZONES_ARM, MSG.DROPZONES_DISARM, MSG.OPEN_OPTIONS, MSG.STORE_WRITE]) {
      assert.equal(senderAdmitted(t, PLAIN_PAGE), false, t);
      assert.equal(senderAdmitted(t, PANEL), true, t);
    }
    assert.equal(senderAdmitted(MSG.PAGE_OPEN, PLAIN_PAGE), true);
    assert.equal(senderAdmitted('stencil-unknown', PANEL), false);
    assert.equal(senderAdmitted('toString', PANEL), false);
  } finally { stub.restore(); }
});
