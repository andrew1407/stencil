// js/core/app/viewerLock.js at the core's mutators (pair contract §6b): a viewer guest on its host's
// project changes nothing through any of them and is told the gate's reason once; an editor guest, a
// viewer on its own local project and a viewer made an editor edit as before.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';
import { makeRig, makeConn, installImageDecode } from '../../helpers/projectTransferRig.js';

const toasts = [];
const canvas = () => ({ width: 0, height: 0, toBlob: (cb, type) => cb(new Blob(['png'], { type })),
  getContext: () => ({ translate() {}, rotate() {}, scale() {}, drawImage() {}, fillRect() {} }) });
const doc = installDom({ createElement: (tag) => (tag === 'canvas' ? canvas() : createStubElement(tag)) });
doc.register('notify-balloon', createStubElement('div', { notify: (msg, type, opts) => toasts.push({ msg, type, key: opts?.key }) }));

const { VIEW_ONLY, viewerLocked, viewerRefuses, assertEditable } = await import('../../../js/core/app/viewerLock.js');
const { EditingBase } = await import('../../../js/core/app/editing.js');
const { SettingsController } = await import('../../../js/core/settings/controller.js');
const { ImageModel } = await import('../../../js/core/image/model.js');
const { applyPastedLayout, installLayout } = await import('../../../js/core/layoutInstall.js');
const { setPointCoord, removePoint, removeLine } = await import('../../../js/core/line/editOps.js');
const { renameLine } = await import('../../../js/core/line/selection.js');
const { flipSelectedLine, nudgeSelected } = await import('../../../js/core/draw/transformOps.js');
const { startDrawingMode } = await import('../../../js/core/draw/mode.js');
const { loadImageFromFile } = await import('../../../js/core/image/loadFlow.js');
const { setBlankColor, createBlankImage } = await import('../../../js/core/image/blankImage.js');
const { pushLayout } = await import('../../../js/core/remote/push.js');
const { HistoryStack, editorMemento } = await import('../../../js/core/historyStack.js');

const HOST = 'https://abcd1234.pair.invalid';
const LAYOUT = { imageWidth: 200, imageHeight: 100, lines: [{ points: [{ x: 1, y: 2 }, { x: 3, y: 4 }] }] };
// The controller's own rule (net/pair/controller.js viewing): a joined view guest, and the link is the host's.
const pairingAs = (access) => {
  const p = { access, viewing: (l) => p.access === 'view' && !!l?.address && l.address === HOST, links: { withLink: (m) => m } };
  return p;
};

// One line, one undo step behind it, on the host's project unless `link` says otherwise.
const editor = (access, link = { address: HOST, remoteId: 'r1', version: 1 }) => {
  const rec = { save: 0, sync: 0, redraw: 0 };
  const app = Object.assign(Object.create(EditingBase.prototype), {
    rec, pairing: pairingAs(access), remoteLink: link, activeProjectId: 'p1',
    lines: [{ color: '#111111', thickness: 1, points: [{ x: 10, y: 20 }, { x: 30, y: 40 }] }],
    currentLine: null, selectedLineIdx: 0, selectedLines: [], coordLineIdx: -1, focusedPtIdx: -1,
    image: {}, originalImage: { width: 200, height: 100 }, canvas: { width: 200, height: 100 },
    cropRect: { x: 0, y: 0, width: 200, height: 100 }, rotationQuarters: 0, mirrored: false, blankColor: '',
    imageFilter: 'none', filterColor: '#7c3aed', pageSize: 'A3', customPageWidth: 21, customPageHeight: 29.7,
    unit: 'cm', color: '#000000', pointColor: '', allowFormulas: false, formulaX: '', formulaY: '', isDrawing: false,
    history: new HistoryStack(),
    renderer: { redraw() { rec.redraw++; }, requestRedraw() {}, effectiveCompareMode: () => 'none', previewFill() {} },
    storage: { saveSoon() { rec.save++; }, save() { rec.save++; } },
    remoteSync: { scheduleRemoteSync() { rec.sync++; } },
    coordTable: { update() {} }, zoomPan: { fitToWindow() {} }, strokeFx: { cancel() {} },
    hideSelectionPanels() {}, showSelectionPanel() {}, deselectLine() {},
    updateInfo() {}, updateButtons() {}, updateCoordStatus() {}, applyUnitToUI() {},
    formula: { validateCtx: () => true }, confirm: async () => true, askAlt: async () => 'confirm',
  });
  app.settings = new SettingsController(app);
  app.imageModel = new ImageModel(app);
  app.history.reset(editorMemento(app));
  app.saveHistory();   // a step to undo
  Object.assign(rec, { save: 0, sync: 0, redraw: 0 });
  return app;
};

// What a refused edit must leave alone, and the calls it must not make.
const state = (app) => JSON.stringify([app.lines, app.cropRect, app.rotationQuarters, app.mirrored, app.imageFilter,
  app.filterColor, app.pageSize, app.formulaX, app.isDrawing, app.history.historyStep, app.history.history.length, app.rec]);

// name → an edit as the context menu, a paste, a key, the panels and the picture's controls make it.
const EDITS = {
  'the context menu\'s filter radio': (app) => app.settings.setImageFilter('bw'),
  'a tint drag': (app) => app.settings.setFilterColor('#00ff00', { persist: false }),
  'the page size': (app) => app.settings.setPageSize('A4'),
  'a formula': (app) => app.settings.setFormula('x', 'x*2'),
  'a pasted layout': (app) => applyPastedLayout(app, LAYOUT),
  'a scripted layout': (app) => installLayout(app, LAYOUT),
  'a quarter turn': (app) => app.imageModel.rotateImage(-1),
  'a flip': (app) => app.imageModel.flipImage(),
  'a crop': (app) => app.imageModel.applyCrop({ x: 0, y: 0, width: 50, height: 50 }),
  undo: (app) => app.undo(),
  redo: (app) => app.redo(),
  'a point\'s coordinate': (app) => setPointCoord(app, 0, 0, 'x', 99),
  'a removed point': (app) => removePoint(app, 0, 0),
  'a removed line': (app) => removeLine(app, 0),
  'a renamed line': (app) => renameLine(app, 0, 'edge'),
  'a line flip': (app) => flipSelectedLine(app, true),
  'a nudge': (app) => nudgeSelected(app, 1, 1),
  'draw mode': (app) => startDrawingMode(app),
  'a replaced picture': (app) => loadImageFromFile(app, { name: 'new.png' }, { replaceInPlace: true }),
  'a recoloured blank': (app) => { app.blankColor = '#ffffff'; setBlankColor(app, '#000000'); },
};

test('a viewer on its host\'s project: every mutator changes nothing and says the gate\'s reason', async () => {
  for (const [name, edit] of Object.entries(EDITS)) {
    const app = editor('view');
    if (name === 'redo') { app.pairing.access = 'edit'; app.undo(); app.pairing.access = 'view'; app.rec.redraw = 0; }
    const before = state(app);
    toasts.length = 0;
    await edit(app);
    assert.equal(state(app), before, `${name} changed the editor`);
    assert.ok(toasts.length >= 1 && toasts.every((t) => t.msg === VIEW_ONLY && t.type === 'fail' && t.key === 'viewer-lock'), `${name} said ${JSON.stringify(toasts)}`);
    clearTimeout(app.rotateSaveTimer);
  }
});

// The same edits the brief names, where nothing locks them.
const edits = async (app) => {
  toasts.length = 0;
  app.settings.setImageFilter('bw');
  assert.equal(app.imageFilter, 'bw');
  assert.ok(app.rec.sync >= 1, 'and it is sent');
  await applyPastedLayout(app, LAYOUT);
  assert.deepEqual(app.lines.map((l) => l.points.length), [2]);
  assert.deepEqual(app.lines[0].points[0], { x: 1, y: 2 });
  app.imageModel.rotateImage(-1);
  assert.equal(app.rotationQuarters, 3);
  const step = app.history.historyStep;
  app.undo();
  assert.equal(app.history.historyStep, step - 1);
  assert.equal(app.rotationQuarters, 0, 'the turn is undone');
  assert.ok(!toasts.some((t) => t.msg === VIEW_ONLY), 'no view-only notice');
};

test('an editor guest edits as before', () => edits(editor('edit')));
test('a viewer whose editor shows its own local project edits as before', () => edits(editor('view', null)));
test('a viewer the host made an editor edits again', async () => {
  const app = editor('view');
  const step = app.history.historyStep;
  app.undo();
  assert.equal(app.history.historyStep, step, 'refused while a viewer');
  app.pairing.access = 'edit';
  await edits(app);
});

test('one predicate: the link decides, and the facade\'s form of it throws the same reason', () => {
  const app = editor('view');
  assert.equal(viewerLocked(app), true);
  assert.equal(viewerLocked(app, null), false, 'a local project');
  assert.equal(viewerLocked(app, { address: 'https://srv.example' }), false, 'another server');
  assert.equal(viewerLocked({ remoteLink: { address: HOST } }), false, 'no pairing');
  assert.throws(() => assertEditable(app), { message: `stencil: ${VIEW_ONLY}` });
  assert.doesNotThrow(() => assertEditable(editor('edit')));
  toasts.length = 0;
  assert.equal(viewerRefuses(editor('edit')), false);
  assert.deepEqual(toasts, []);
});

test('a burst of refusals shares one toast key, so it reads once', () => {
  const app = editor('view');
  toasts.length = 0;
  for (let i = 0; i < 20; i++) app.settings.setFilterColor(`#0000${10 + i}`, { persist: false });
  assert.equal(new Set(toasts.map((t) => t.key)).size, 1);
  assert.equal(app.filterColor, '#7c3aed');
});

// Project meta: the real controller over a store that records its writes.
const metaRig = (access, { active = true } = {}) => {
  const conn = makeConn(HOST);
  const rig = makeRig({ conn, meta: { blank: true, blankColor: '#ffffff', address: active ? undefined : HOST, remoteId: 'r1' } });
  const wrote = [];
  for (const m of ['rename', 'setColor', 'setDescription', 'setKeywords', 'setBlankColor', 'setExpiration'])
    rig.store[m] = (id, v) => { wrote.push([m, id, v]); return { id, name: 'Local', keywords: [], expiresAt: 5 }; };
  rig.store.nameExists = () => false;
  rig.host.pairing = pairingAs(access);
  rig.host.activeProjectId = active ? 'p1' : 'other';
  rig.host.remoteLink = active ? { address: HOST, remoteId: 'r1', version: 1 } : null;
  return { ...rig, conn, wrote };
};
const META = {
  rename: (c) => c.renameProject('p1', 'Renamed'),
  colour: (c) => c.setProjectColor('p1', '#ff5623'),
  description: (c) => c.setProjectDescription('p1', 'mine now'),
  keywords: (c) => c.setProjectKeywords('p1', ['a']),
  'blank colour': (c) => c.setProjectBlankColor('p1', '#000000'),
};

test('a viewer\'s rename, colour, notes and blank colour of the host\'s project are refused, open or stored', async () => {
  for (const active of [true, false]) for (const [name, write] of Object.entries(META)) {
    const { ctrl, wrote, conn, calls } = metaRig('view', { active });
    toasts.length = 0;
    assert.equal(write(ctrl), null, name);
    await new Promise((r) => setTimeout(r, 0));
    assert.deepEqual(wrote, [], `${name} wrote the store`);
    assert.deepEqual(conn.calls, [], `${name} reached the host`);
    assert.ok(!calls.some((c) => c[0] === 'setBlankColor'), `${name} recoloured`);
    assert.deepEqual(toasts.map((t) => t.msg), [VIEW_ONLY], name);
  }
});

test('an editor guest\'s rename lands and is sent; a host\'s adopted colour (local) is never refused', async () => {
  const { ctrl, wrote, conn } = metaRig('edit');
  assert.ok(ctrl.renameProject('p1', 'Renamed'));
  await new Promise((r) => setTimeout(r, 0));
  assert.deepEqual(wrote, [['rename', 'p1', 'Renamed']]);
  assert.deepEqual(conn.calls.map((c) => c[0]), ['updateProject']);
  const viewer = metaRig('view');
  assert.ok(viewer.ctrl.setProjectColor('p1', '#112233', { local: true }));
  assert.deepEqual(viewer.wrote, [['setColor', 'p1', '#112233']]);
});

test('a viewer sends no write: an explicit save and an expiry stay off the host', async () => {
  const app = editor('view');
  const conn = makeConn(HOST);
  app.connections = { get: () => conn };
  const said = [];
  assert.equal(await pushLayout(app, { toast: (...a) => said.push(a), saved() {}, live: () => true }), null);
  const { ctrl, conn: c2 } = metaRig('view');
  ctrl.setProjectExpiration('p1', { expiresAt: 0 });
  await new Promise((r) => setTimeout(r, 0));
  assert.deepEqual([conn.calls, c2.calls, said], [[], [], []]);
});

test('a guest\'s new blank, viewer or editor, leaves the host\'s filter alone and starts clean once off that project', async () => {
  for (const access of ['view', 'edit']) {
    const app = editor(access);
    Object.assign(app, { imageFilter: 'bw', pageSize: 'A4' }, { storage: { ...app.storage, incognito: false } });
    const seen = [];
    Object.assign(app.pairing, { state: { role: 'guest', status: 'joined', address: HOST },
      leaveHostProject() { seen.push([app.imageFilter, app.rec.save, app.rec.sync]); app.remoteLink = null; } });
    const decode = installImageDecode(() => {});
    toasts.length = 0;
    try {
      await createBlankImage(app, { color: '#ff0000', width: 40, height: 30 });
      assert.deepEqual(seen, [['bw', 0, 0]], `${access}: the host's project kept its filter, unsaved and unsent`);
      assert.equal(app.remoteLink, null, 'the blank is new work: the editor left the host\'s project');
      assert.equal(app.imageFilter, 'none');
      assert.deepEqual(toasts, [], 'nothing was refused');
    } finally { decode.restore(); }
  }
});
