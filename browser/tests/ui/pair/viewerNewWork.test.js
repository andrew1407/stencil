// A viewer guest's new work (pair contract §6a, §6b): it is never offered its host — a new image stays
// here without asking, no picker or project row lists the host, and every call that names the host
// address refuses with the view-only reason before any request. An editor guest is offered it as before.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';
import { makeRig, makeConn } from '../../helpers/projectTransferRig.js';
import { createStencil, makeApp } from '../../helpers/stencilApiRig.js';

const toasts = [];
const doc = installDom();
doc.register('notify-balloon', createStubElement('div', { notify: (msg) => toasts.push(msg) }));

const { VIEW_ONLY, hostReadOnly } = await import('../../../js/core/app/viewerLock.js');
const { placeNewImage, pickerOf, targetUrls } = await import('../../../js/ui/pair/guest/target.js');
const { hostRowItems } = await import('../../../js/ui/pair/guest/rowItems.js');
const { publishIncognitoToServer } = await import('../../../js/core/launch/incognitoFlow.js');
const { openImageHere } = await import('../../../js/core/launch/openFlow.js');

const HOST = 'https://abcd1234.pair.invalid';
const SRV = 'https://srv.example';
const SAID = { message: `stencil: ${VIEW_ONLY}` };

// The controller's own rule (net/pair/controller.js viewing) over a joined guest's state.
const pairingAs = (access) => {
  const p = {
    access,
    get state() { return { role: 'guest', status: 'joined', address: HOST, peerName: 'Ann', access: p.access }; },
    viewing: (l) => p.access === 'view' && !!l?.address && l.address === HOST,
    links: { note() {}, linkOf: () => null, localOf: () => null },
  };
  return p;
};

const guest = (access, { onHost = true } = {}) => {
  const asked = [];
  const app = {
    asked, pairing: pairingAs(access), remoteLink: onHost ? { address: HOST, remoteId: 'r1' } : null,
    image: {}, activeProjectId: 'p1', connections: { urls: [SRV, HOST], get: () => null },
    storage: { incognito: false, newTemporary() {}, save() {} }, tabs: { reportActive() {}, reportIncognito() {} },
    zoomPan: { syncViewportHeight() {} }, updateIncognitoUI() {},
    askAlt: async (q) => { asked.push(q); return 'confirm'; },
  };
  return app;
};

test('a viewer\'s new image stays here without the question, and never on the host\'s open project', async () => {
  for (const onHost of [true, false]) {
    const app = guest('view', { onHost });
    toasts.length = 0;
    const placed = await placeNewImage(app);
    assert.deepEqual(app.asked, [], 'not asked "to the host or local?"');
    assert.equal(placed.address, null);
    assert.equal(placed.fresh, onHost, 'over the host\'s project it starts a project of its own');
    if (onHost) assert.equal(app.remoteLink, null, 'the editor left the host\'s project');
    assert.deepEqual(toasts, []);
  }
});

test('a viewer that names its host is refused with the reason, before anything changes', async () => {
  const app = guest('view');
  toasts.length = 0;
  assert.equal(await placeNewImage(app, { address: HOST, answered: true }), undefined);
  assert.deepEqual(toasts, [VIEW_ONLY]);
  assert.deepEqual(app.remoteLink, { address: HOST, remoteId: 'r1' }, 'the editor was not cleared');
});

test('an editor guest is still asked, and its pickers start on the host', async () => {
  const app = guest('edit');
  const placed = await placeNewImage(app);
  assert.equal(app.asked.length, 1);
  assert.equal(placed.address, HOST);
  assert.deepEqual(targetUrls(app), [SRV, HOST]);
  assert.equal(pickerOf(app).pick, HOST);
  assert.equal(hostReadOnly(app), false);
});

test('a viewer\'s pickers list the servers alone and start on none', () => {
  const app = guest('view');
  assert.equal(hostReadOnly(app), true);
  assert.deepEqual(targetUrls(app), [SRV]);
  assert.deepEqual(pickerOf(app).urls, [SRV]);
  assert.equal(pickerOf(app).pick, '');
});

test('a viewer\'s project rows offer no save, move or copy to the host; a local copy of the host\'s stays', () => {
  const row = (app, meta) => hostRowItems({ app, meta, serverLinked: false, render() {}, scrollRowIntoView() {}, menuBtn: null, openElsewhere: () => false })
    .map((i) => i.label);
  assert.deepEqual(row(guest('view'), { id: 'l1', name: 'Mine' }), []);
  assert.deepEqual(row(guest('view'), { id: 'h1', address: HOST, remoteId: 'r1' }), ['Make a local copy']);
  assert.deepEqual(row(guest('edit'), { id: 'l1', name: 'Mine' }), ['Save to host', 'Move to host', 'Copy to host']);
});

test('a viewer\'s save, move or copy to the host refuses before any request; an editor\'s reaches it', async () => {
  const flows = {
    move: (r) => r.ctrl.moveProjectToServer('p1', HOST),
    copy: (r) => r.ctrl.copyProjectToServer('p1', HOST),
    'a copy on the host': (r) => r.ctrl.copyProject({ remote: { serverUrl: HOST, id: 'r1', name: 'Shared' }, what: 'image' }),
  };
  for (const [name, run] of Object.entries(flows)) {
    const conn = makeConn(HOST, { listProjects: async () => [] });
    const rig = makeRig({ conn, payload: { layout: {} } });
    rig.host.pairing = pairingAs('view');
    await assert.rejects(() => run(rig), SAID, name);
    assert.deepEqual(conn.calls.filter((c) => c[0] !== 'getProject'), [], `${name} wrote to the host`);
  }
  const editorConn = makeConn(HOST);
  const editor = makeRig({ conn: editorConn, payload: { layout: {} } });
  editor.host.pairing = pairingAs('edit');
  await editor.ctrl.copyProjectToServer('p1', HOST).catch(() => {});
  assert.equal(editorConn.calls[0]?.[0], 'createProject', 'an editor guest\'s copy reaches the host');
  const app = guest('view');
  const conn = makeConn(HOST);
  app.connections = { get: () => conn };
  await assert.rejects(() => publishIncognitoToServer(app, HOST), SAID);
  assert.throws(() => openImageHere(app, { name: 'a.png' }, false, HOST), SAID);
  assert.deepEqual(conn.calls, []);
});

// What the e2e asserts at the console: stencil.blank / newEditor / load with the host's address.
test('the facade\'s blank, newEditor and load naming the host throw the reason and touch nothing', async () => {
  const conn = makeConn(HOST);
  const app = makeApp({ remoteLink: null, image: null });
  app.pairing = pairingAs('view');
  app.connections = { urls: [HOST], get: (u) => (u === HOST ? conn : null) };
  const stencil = createStencil(app);
  const before = app.calls.length;
  await assert.rejects(() => stencil.blank('#ff0000', { address: HOST }), SAID);
  assert.throws(() => stencil.newEditor({ address: HOST }), SAID);
  await assert.rejects(() => stencil.load('https://img.example/a.png', { address: HOST }), SAID);
  assert.equal(app.calls.length, before, 'the editor was not reset');
  assert.deepEqual(conn.calls, [], 'no request reached the host');
  assert.equal(app.pendingRemoteAddress ?? null, null);
});
