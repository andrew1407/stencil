// src/popup/assistant/pictures/actions.js — where a reply picture goes (llm-chat.md §14.1–§14.2):
// locally the editor hand-off (behind the tab to save, in front to open), on a server the project
// then its original, and Open & replace into the panel's own editor.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createDownloader, createPictureActions, pictureHandoff } from '../../../../src/popup/assistant/pictures/actions.js';
import { MSG } from '../../../../src/lib/messages.js';

const PIC = { mediaType: 'image/png', data: 'iVBORw0KGgo=', dataUrl: 'data:image/png;base64,iVBORw0KGgo=', width: 640, height: 480 };
const CONN = { url: 'https://s.test', token: 'tok' };

// A recording rig: every openTab, every panel message and every REST call, in order.
const rig = ({ editors = [], importReplies = [], tabId = null, names = [] } = {}) => {
  const opened = []; const asked = []; const rest = [];
  const fetchImpl = async (url, init) => {
    const u = new URL(url);
    rest.push({ method: init.method, path: u.pathname, query: Object.fromEntries(u.searchParams), body: init.body });
    const body = u.pathname === '/projects' ? { id: 'p1', name: JSON.parse(init.body).name } : { ok: true };
    return { ok: true, status: 201, json: async () => body };
  };
  const actions = createPictureActions({
    ask: async (msg) => {
      asked.push(msg);
      if (msg.type === MSG.EDITOR_LIST) return { ok: true, editors };
      if (msg.type === MSG.EDITOR_IMPORT) return importReplies.shift() || { ok: true };
      return { ok: true };
    },
    getConnections: () => [CONN],
    getEditorTabId: () => tabId,
    serverNames: () => names,
    getPage: async () => 'A4',
    openTab: async (payload, opts) => { opened.push({ payload, opts }); },
    fetchImpl,
  });
  return { actions, opened, asked, rest };
};

test('the hand-off is a fresh local image: bytes inline, no provenance, the page size', () => {
  assert.deepEqual(pictureHandoff(PIC, 'cat (generated)', 'A3'), {
    dataUrl: PIC.dataUrl, name: 'cat (generated).png', page: { size: 'A3' }, source: '', resource: '', incognito: false,
  });
});

test('Save as project · Locally opens the editor BEHIND the current tab, named free of every editor\'s projects', async () => {
  const r = rig({ editors: [{ projects: [{ name: 'cat (generated)' }] }, { projects: [] }] });
  const done = await r.actions.saveTo(PIC, { name: 'cat.png' }, { kind: 'local', label: 'Locally' });
  assert.equal(done.name, 'cat (generated) 2');
  assert.equal(r.opened.length, 1);
  assert.deepEqual(r.opened[0].opts, { active: false, query: { description: 'Generated from "cat"' } });
  assert.equal(r.opened[0].payload.name, 'cat (generated) 2.png');
  assert.equal(r.opened[0].payload.page.size, 'A4');
  assert.equal(r.rest.length, 0, 'a local save never reaches a server');
});

test('Save as project and open · Locally opens the editor focused', async () => {
  const r = rig();
  await r.actions.saveTo(PIC, { name: '' }, { kind: 'local', label: 'Locally' }, { open: true });
  assert.deepEqual(r.opened[0].opts, { active: true });
  assert.equal(r.opened[0].payload.name, 'Generated image.png');
});

test('a server save is POST /projects, then POST its original with ext, w and h — never opened', async () => {
  const r = rig({ names: ['cat (generated)'] });
  const done = await r.actions.saveTo(PIC, { name: 'cat.png' }, { kind: 'server', url: CONN.url, label: 's.test' });
  assert.deepEqual(r.rest.map((c) => `${c.method} ${c.path}`), ['POST /projects', 'POST /projects/p1/files/original']);
  assert.deepEqual(JSON.parse(r.rest[0].body), {
    name: 'cat (generated) 2', description: 'Generated from "cat"', hasImage: true, imageW: 640, imageH: 480,
  });
  assert.deepEqual(r.rest[1].query, { ext: 'png', w: '640', h: '480' });
  assert.deepEqual([...r.rest[1].body], [0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]);
  assert.deepEqual(done, { name: 'cat (generated) 2', where: 'on s.test', projectId: 'p1' });
  assert.equal(r.opened.length, 0);
});

test('and open on a server opens that remote project by reference, focused, with no bytes', async () => {
  const r = rig();
  await r.actions.saveTo(PIC, { name: '' }, { kind: 'server', url: CONN.url, label: 's.test' }, { open: true });
  assert.deepEqual(r.opened[0], {
    payload: { server: { url: CONN.url, id: 'p1' }, name: 'Generated image', incognito: false }, opts: { active: true },
  });
});

test('a server no longer saved is refused before any request', async () => {
  const r = rig();
  await assert.rejects(r.actions.saveTo(PIC, {}, { kind: 'server', url: 'https://gone.test' }), /no saved connection/);
  assert.equal(r.rest.length, 0);
});

test('Save a copy lands at the origin\'s server home, else locally in the background', async () => {
  const onServer = rig();
  await onServer.actions.saveCopy(PIC, { name: 'p', serverUrl: CONN.url });
  assert.equal(onServer.rest.length, 2);
  const local = rig();
  await local.actions.saveCopy(PIC, { name: 'p' });
  assert.deepEqual(local.opened[0].opts, { active: false, query: { description: 'Generated from "p"' } });
});

test('Open & replace asks the panel\'s editor, replaces after the chooser, then focuses it', async () => {
  const r = rig({ tabId: 7, importReplies: [{ ok: false, needsChoice: true }, { ok: true, projectName: 'Kitchen' }] });
  const done = await r.actions.openReplace(PIC, { name: 'Kitchen' });
  const imports = r.asked.filter((m) => m.type === MSG.EDITOR_IMPORT);
  assert.deepEqual(imports.map((m) => m.mode), ['ask', 'replace']);
  assert.equal(imports[0].tabId, 7);
  assert.deepEqual(imports[0].image, { name: 'Kitchen (generated).png', kind: 'img', src: PIC.dataUrl, source: '' });
  assert.ok(r.asked.some((m) => m.type === MSG.EDITOR_FOCUS_TAB && m.tabId === 7));
  assert.deepEqual(done, { name: 'Kitchen', where: 'in the open editor' });
  assert.equal(r.opened.length, 0);
});

test('Open & replace with no editor under the panel opens a new focused editor', async () => {
  const r = rig();
  const done = await r.actions.openReplace(PIC, null);
  assert.equal(r.asked.length, 0);
  assert.deepEqual(r.opened[0].opts, { active: true });
  assert.equal(done.where, 'in a new editor');
});

// chrome.downloads and URL doubles: every object URL made and revoked, every listener added and removed.
const downloadRig = ({ fail = false } = {}) => {
  const rig = { live: 0, listeners: new Set(), asked: [] };
  rig.urlApi = { createObjectURL: (blob) => { rig.live++; rig.blob = blob; return 'blob:x'; }, revokeObjectURL: () => { rig.live--; } };
  rig.downloads = {
    download: async (opts) => { rig.asked.push(opts); if (fail) throw new Error('Invalid filename'); return 5; },
    onChanged: { addListener: (fn) => rig.listeners.add(fn), removeListener: (fn) => rig.listeners.delete(fn) },
  };
  rig.fire = (delta) => [...rig.listeners].forEach((fn) => fn(delta));
  return rig;
};

test('Download writes the bytes as they came through chrome.downloads, named by §14.3 with the type\'s extension', async () => {
  const d = downloadRig();
  const actions = createPictureActions({ download: createDownloader({ downloads: d.downloads, urlApi: d.urlApi }) });
  const done = await actions.download({ ...PIC, mediaType: 'video/webm' }, { name: 'cat.png' });
  assert.deepEqual(d.asked, [{ url: 'blob:x', filename: 'cat (generated).webm' }]);
  assert.equal(d.blob.type, 'video/webm');
  assert.deepEqual([...new Uint8Array(await d.blob.arrayBuffer())], [0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]);
  assert.deepEqual(done, { name: 'cat (generated).webm', where: '' });
  d.fire({ id: 9, state: { current: 'complete' } });
  d.fire({ id: 5, state: { current: 'in_progress' } });
  assert.equal(d.live, 1, 'held while its own download runs');
  d.fire({ id: 5, state: { current: 'complete' } });
  assert.deepEqual([d.live, d.listeners.size], [0, 0]);
});

test('a refused download gives its URL back and fails; with no downloads API an <a download> is clicked', async () => {
  const d = downloadRig({ fail: true });
  await assert.rejects(createDownloader({ downloads: d.downloads, urlApi: d.urlApi })(PIC, 'n.png'), /Invalid filename/);
  assert.deepEqual([d.live, d.listeners.size], [0, 0]);
  const plain = downloadRig();
  const a = { clicked: 0, click() { this.clicked++; } };
  await createDownloader({ downloads: null, urlApi: plain.urlApi, doc: { createElement: () => a }, ttlMs: 0 })(PIC, 'Generated image.png');
  assert.deepEqual([a.href, a.download, a.clicked], ['blob:x', 'Generated image.png', 1]);
  await new Promise((r) => setTimeout(r, 5));
  assert.equal(plain.live, 0);
});
