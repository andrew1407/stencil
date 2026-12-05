// js/core/image/loadFlow.js: the newest of overlapping loads wins whatever order the decodes land
// in, and a .stencil link made after the call (open-and-link) survives the decode's unlink.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';

installDom().register('notify-balloon', createStubElement('div', { notify: () => {} }));
const { loadImageFromFile, loadOverCurrent, replaceQuestion, SHARED_REPLACE_NOTE } = await import('../../../js/core/image/loadFlow.js');
const { netPorts } = await import('../../../js/net/ports.js');

// Each decode waits until the test releases it, by file name, so the order is the test's.
const pending = new Map();
globalThis.FileReader = class {
  readAsDataURL(file) { queueMicrotask(() => this.onload({ target: { result: `data:${file.name}` } })); }
};
globalThis.Image = class {
  get naturalWidth() { return 10; }
  get naturalHeight() { return 10; }
  set src(v) { pending.set(v.slice(5), () => this.onload()); }
};
const tick = () => new Promise((r) => setTimeout(r, 0));
const release = async (name) => { pending.get(name)(); await tick(); };

const makeApp = () => ({
  net: netPorts, lines: [], activeProjectId: 'p1', storage: { temporary: false, incognito: false },
  stencilSync: { handle: null, unlink() { this.handle = null; } },
});

test('overlapping loads: the newest wins even when the older picture decodes last', async () => {
  const app = makeApp();
  loadImageFromFile(app, { name: 'first.png' }, { replaceInPlace: true });
  loadImageFromFile(app, { name: 'second.png' }, { replaceInPlace: true });
  await tick();
  await release('second.png');
  assert.equal(app.imageBaseName, 'second');
  const newest = app.originalImage;
  await release('first.png');
  assert.equal(app.imageBaseName, 'second', 'the stale decode does no bookkeeping');
  assert.equal(app.originalImage, newest, 'and never becomes the original');
  assert.equal(app.imageDataUrl, 'data:second.png');
});

test('a fresh load drops the previous file link, but keeps one made after the call', async () => {
  const app = makeApp();
  app.stencilSync.handle = 'old.stencil';
  loadImageFromFile(app, { name: 'a.png' });
  await tick();
  await release('a.png');
  assert.equal(app.stencilSync.handle, null, 'the old file never receives the new project');
  loadImageFromFile(app, { name: 'b.png' });
  app.stencilSync.handle = 'opened.stencil';
  await tick();
  await release('b.png');
  assert.equal(app.stencilSync.handle, 'opened.stencil');
});

// A paste or a blank laid over a server project swaps its picture only: named after the clipboard's file
// ("image"), the project was renamed here and on the server (desktop twin: SourceOpener::loadOverCurrent).
test('a picture laid over a server-linked project keeps the project\'s name', async () => {
  const calls = { renames: [], saves: 0, fails: [], puts: [] };
  const conn = { url: 'http://s', putFile: async (id, kind) => { calls.puts.push([id, kind]); return { json: async () => ({ originalHash: 'h' }) }; } };
  document.register('notify-balloon', createStubElement('div', { notify: (msg, type) => { if (type === 'fail') calls.fails.push(msg); } }));
  const link = { address: 'http://s', remoteId: 'r1', version: 3 };
  const app = {
    ...makeApp(), image: {}, remoteLink: link, imageBaseName: 'Floor plan', canvas: { width: 10, height: 10 },
    selectedLineIdx: -1, selectedLines: [], coordLineIdx: -1,
    imageModel: { roundRect: (r) => r, defaultCropRect: () => ({ x: 0, y: 0, width: 10, height: 10 }), rebuildCroppedImage() {} },
    history: { reset() {} }, renderer: { redraw() {} }, zoomPan: { fitToWindow() {} }, coordTable: { update() {} },
    hideSelectionPanels() {}, deselectLine() {}, updateButtons() {}, updateInfo() {}, updateCoordStatus() {}, updateProjectTitle() {},
    projectTransfer: { renameProject: (...a) => calls.renames.push(a) },
    connections: { get: () => conn }, remoteSync: { noteOwnOriginal() {}, saveToServer: async () => {} },
    tabs: { reportActive() {}, reportIncognito() {} },
  };
  app.storage = { temporary: false, incognito: false, save: () => { calls.saves++; }, store: { getMeta: () => null } };
  loadOverCurrent(app, { name: 'image.png', arrayBuffer: async () => new ArrayBuffer(4) });
  await tick();
  await release('image.png');
  await tick();
  assert.deepEqual(calls.fails, [], 'the load settled');
  assert.equal(calls.saves, 1, 'in place, over the same project');
  assert.deepEqual([app.remoteLink, calls.puts], [link, [['r1', 'original']]], 'still linked, its picture uploaded');
  assert.deepEqual(calls.renames, [], 'and never renamed after the pasted file');
});

// The paste and blank confirms ask through replaceQuestion: over a server project, whose picture the replace writes
// for everyone on it, they say so; over a local one, or a host's project a guest's picture leaves, the plain question.
test('a replace question says its collaborators see the new image only when the server\'s picture is replaced', () => {
  const q = 'Replace current image with pasted image?';
  assert.equal(SHARED_REPLACE_NOTE, 'Everyone sharing this project will see the new image.');
  assert.equal(replaceQuestion({ image: {}, remoteLink: { address: 'https://s', remoteId: 'r' } }, q), `${q} ${SHARED_REPLACE_NOTE}`);
  assert.equal(replaceQuestion({ image: {}, remoteLink: { address: 'https://s' } }, q, { address: 'https://t' }), q,
    'a server chosen for the new picture starts a project there');
  assert.equal(replaceQuestion({ image: {}, remoteLink: null }, q), q, 'a local project');
  assert.equal(replaceQuestion({ image: null, remoteLink: { address: 'https://s' } }, q), q, 'nothing open to replace');
  const guest = { image: {}, remoteLink: { address: 'pair://h' }, pairing: { state: { role: 'guest', address: 'pair://h' } } };
  assert.equal(replaceQuestion(guest, q), q, 'a guest\'s picture over its host\'s starts a local project instead');
});
