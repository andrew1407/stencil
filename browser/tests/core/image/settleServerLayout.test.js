// A server's (or a paired peer's) layout on load is data (js/core/image/settle.js, loadFlow.js): a
// crop that is no rect of finite numbers falls back to the default, a real one is clamped inside
// the picture, the lines pass the whitelist — and an incognito load never creates on a server.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';

const fails = [];
installDom().register('notify-balloon', createStubElement('div', { notify: (msg, type) => { if (type === 'fail') fails.push(msg); } }));
const { settleLoadedImage } = await import('../../../js/core/image/settle.js');
const { loadImageFromFile } = await import('../../../js/core/image/loadFlow.js');
const { ImageModel } = await import('../../../js/core/image/model.js');
const { RemoteSyncController } = await import('../../../js/core/remote/syncController.js');
const { normalizeCropRect } = await import('../../../js/core/layout.js');
const { netPorts } = await import('../../../js/net/ports.js');

globalThis.FileReader = class { readAsDataURL(file) { queueMicrotask(() => this.onload({ target: { result: `data:${file.name}` } })); } };
globalThis.Image = class {
  get naturalWidth() { return 40; }
  get naturalHeight() { return 30; }
  get width() { return 40; }
  get height() { return 30; }
  set src(v) { queueMicrotask(() => this.onload()); }
};
const tick = () => new Promise((r) => setTimeout(r, 0));

const rig = (over = {}) => {
  const calls = { created: [], promoted: 0, saves: 0 };
  const conn = { url: 'http://s', createProject: async (body) => { calls.created.push(body); return { id: 'r1', version: 0 }; },
    putFile: async () => ({ json: async () => ({}) }), updateProject: async () => ({ version: 1 }) };
  const app = {
    net: netPorts, remoteLink: null, connections: { get: () => conn }, activeProjectId: null,
    originalImage: { width: 40, height: 30 }, image: {}, canvas: { width: 40, height: 30 },
    rotationQuarters: 0, lines: [], pageSize: 'A4', pageFit: 'crop', unit: 'cm', customPageWidth: 21, customPageHeight: 29.7,
    selectedLineIdx: -1, selectedLines: [], coordLineIdx: -1, pendingLines: null,
    imageFilter: 'none', filterColor: '#000000', allowFormulas: false, formulaX: '', formulaY: '',
    history: { reset() {}, push() {} }, renderer: { redraw() {}, restingBase: () => ({}) }, coordTable: { update() {} },
    zoomPan: { fitToWindow() {} }, hideSelectionPanels() {}, updateButtons() {}, deselectLine() {}, updateInfo() {},
    updateCoordStatus() {}, updateProjectTitle() {},
    storage: { temporary: true, incognito: false, save() { calls.saves++; }, saveSoon() {},
      promoteTemporaryToProject() { calls.promoted++; }, store: { getMeta: () => null } },
    tabs: { reportActive() {}, reportIncognito() {} }, stencilSync: { handle: null, unlink() {} },
    settings: { syncFormulaUI() {}, showFormulaError() {} },
    ...over,
  };
  app.imageModel = Object.assign(new ImageModel(app), { rebuildCroppedImage() {} });
  app.remoteSync = new RemoteSyncController(app);
  return { app, calls };
};
const open = (app, layout) => settleLoadedImage(app, new File([new Uint8Array(4)], 'img.png'),
  { remoteId: 'r1', address: 'http://s', landing: false, keepZoom: true }, { remoteLayout: layout });
const inside = (r) => Number.isInteger(r.x) && Number.isInteger(r.y) && r.width >= 1 && r.height >= 1
  && r.x >= 0 && r.y >= 0 && r.x + r.width <= 40 && r.y + r.height <= 30;

test('a crop that is no rect of finite numbers is no crop: the picture gets its default one', async () => {
  const hostile = [{ x: 'a', y: null, w: 'x', h: {} }, { x: 0, y: 0, w: Infinity, h: 3 }, { x: 0, y: 0 }, 'rect', [1, 2, 3, 4], { x: NaN, y: 0, w: 4, h: 3 }];
  for (const cropRect of hostile) {
    assert.equal(normalizeCropRect(cropRect), null, JSON.stringify(cropRect));
    const { app } = rig();
    await open(app, { cropRect, lines: [] });
    assert.ok(inside(app.cropRect), `${JSON.stringify(cropRect)} → ${JSON.stringify(app.cropRect)}`);
    assert.deepEqual(app.cropRect, app.imageModel.defaultCropRect());
  }
});

test('a real {x,y,w,h} crop is kept, a legacy {width,height} one too (stored before the rename), and one reaching outside the picture is clamped', async () => {
  for (const [cropRect, want] of [
    [{ x: 4, y: 3, w: 20, h: 10 }, { x: 4, y: 3, width: 20, height: 10 }],
    [{ x: 4, y: 3, width: 20, height: 10 }, { x: 4, y: 3, width: 20, height: 10 }],
    [{ x: -50, y: 1e9, w: 1e9, h: -7 }, { x: 0, y: 29, width: 40, height: 1 }],
  ]) {
    const { app } = rig();
    await open(app, { cropRect, lines: [] });
    assert.deepEqual(app.cropRect, want ?? app.imageModel.defaultCropRect());
  }
});

test('the layout\'s lines pass the whitelist, its turn must be an integer, and a long formula is not kept', async () => {
  const { app } = rig();
  await open(app, {
    rotationQuarters: '1', mirrored: 'yes', imageFilter: 'bw', allowFormulas: true, formulaX: `x${'+1'.repeat(600)}`, formulaY: 'y+1',
    lines: [{ points: [{ x: 1, y: 2, evil: 1 }, { x: 'NaN', y: 3 }, null], color: '#f00', onclick: 'x' }, 'not a line', null],
  });
  assert.deepEqual(app.lines, [{ points: [{ x: 1, y: 2 }], color: '#f00', locked: false }]);
  assert.deepEqual([app.rotationQuarters, app.mirrored], [0, false]);
  assert.deepEqual([app.imageFilter, app.formulaX, app.formulaY], ['bw', '', 'y+1']);
});

test('no stored layout resets the filter and formulas the last project left', async () => {
  const { app } = rig({ imageFilter: 'sepia', allowFormulas: true, formulaX: 'x*2' });
  await open(app, null);
  assert.deepEqual([app.imageFilter, app.allowFormulas, app.formulaX], ['none', false, '']);
});

test('an incognito load with a server address creates nothing there and is never promoted', async () => {
  for (const incognito of [true, false]) {
    fails.length = 0;
    const { app, calls } = rig();
    app.storage.incognito = incognito;
    app.pendingRemoteAddress = 'http://s';
    loadImageFromFile(app, new File([new Uint8Array(4)], 'img.png'), { address: 'http://s', landing: false, keepZoom: true });
    for (let i = 0; i < 6; i++) await tick();
    assert.deepEqual(fails, []);
    assert.equal(calls.created.length, incognito ? 0 : 1, `incognito ${incognito}`);
    assert.equal(calls.promoted, incognito ? 0 : 1);
    assert.equal(app.remoteLink === null, incognito, 'an incognito picture is linked to no server');
    assert.equal(app.pendingRemoteAddress, null, 'the armed address is spent either way');
  }
});
