// The arrival on the storage routes (js/core/storage/storage.js), on a real Storage over the stub
// page: an open plays the dust once its image is decoded and the saved scroll is in place, in the
// same tick; a peer's edit synced in from another tab repaints without it. A project switched to
// takes nothing of the last one's lines: its points table and selection start empty.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { mountStorage } from '../../helpers/storageRig.js';
import { ASSEMBLING_CLASS } from '../../../js/ui/motion.js';
import { HOLDING_CLASS } from '../../../js/ui/motion/control/canvasLeave.js';

// The decode lands the moment src is set: onload is always assigned first.
class InstantImage {
  set src(v) { this.url = v; this.onload?.(); }
  get src() { return this.url; }
}

const rigWithDecode = (t) => {
  const prior = globalThis.Image;
  globalThis.Image = InstantImage;
  t.after(() => { globalThis.Image = prior; });
  const r = mountStorage(t, { image: false, app: {
    imageModel: { defaultCropRect: () => ({ x: 0, y: 0, width: 200, height: 100 }), rebuildCroppedImage() {} },
    updateCoordStatus() {},
  } });
  Object.assign(r.app.zoomPan, { setZoom(z) { this.zoom = z; }, fitToWindow() {}, fitScale: () => 0 });
  // The arrival hands its layers over at the call: the scroll it saw is the scroll it snapshots.
  const arrivals = [];
  const layers = r.app.renderer.layers;
  r.app.renderer.layers = () => {
    arrivals.push([r.viewport.scrollLeft, r.viewport.scrollTop]);
    return layers();
  };
  return { ...r, arrivals };
};

const saved = (image) => ({ image, layout: { zoom: 2, scrollLeft: 35, scrollTop: 47, lines: [] } });

test('opening a saved project arrives, after its saved scroll and in the decode\'s own tick', (t) => {
  const r = rigWithDecode(t);
  r.storage.activeId = 'p1';
  r.storage.loadPayloadIntoApp(saved('data:image/png;base64,AAAA'), { landing: true });
  assert.deepEqual(r.arrivals, [[35, 47]], 'one arrival, over the slice the user will see');
  assert.ok(r.viewport.classList.contains(ASSEMBLING_CLASS), 'the canvas waits behind its motes');
  assert.equal(r.app.zoomPan.zoom, 2);
});

test('a project switched away mid-decode never arrives', (t) => {
  const r = rigWithDecode(t);
  r.storage.activeId = 'p1';
  const decoding = { onload: null, src: '' };
  globalThis.Image = class { constructor() { return decoding; } };
  r.storage.loadPayloadIntoApp(saved('data:image/png;base64,AAAA'), { landing: true });
  r.storage.activeId = 'p2';
  decoding.onload();
  assert.deepEqual(r.arrivals, []);
});

test('a peer\'s edit synced in from another tab repaints without the arrival', (t) => {
  const r = rigWithDecode(t);
  r.storage.store.upsert({ id: 'p1', name: 'peer' }, saved('data:image/png;base64,BBBB'));
  r.storage.activeId = 'p1';
  r.app.imageDataUrl = 'data:image/png;base64,AAAA';
  r.storage.syncActiveFromStorage();
  assert.equal(r.app.imageDataUrl, 'data:image/png;base64,BBBB', 'the peer\'s picture was loaded');
  assert.deepEqual(r.arrivals, [], 'and it did not dissolve in under the reader');
  assert.ok(!r.viewport.classList.contains(ASSEMBLING_CLASS));
});

test('opening a project with no lines empties the points table and the last selection', (t) => {
  const r = rigWithDecode(t);
  Object.assign(r.app, { lines: [{ points: [{ x: 1, y: 2 }] }], selectedLineIdx: 0, selectedLines: [0],
    coordLineIdx: 0, currentLine: { points: [] } });
  r.app.coordTable.update(r.app.lines[0].points);
  r.storage.activeId = 'p2';
  r.storage.loadPayloadIntoApp(saved('data:image/png;base64,AAAA'), { landing: true });
  assert.equal(r.app.coordTable.shown, null, 'the table is emptied, not left on the last project\'s points');
  assert.equal(r.app.coordTable.line, -1, '…and names no line');
  assert.deepEqual([r.app.selectedLineIdx, r.app.selectedLines, r.app.currentLine], [-1, [], null],
    'nothing selected or in progress names a line this project lacks');
});

test('opening a project with lines lists its last line\'s points', (t) => {
  const r = rigWithDecode(t);
  const pts = [{ x: 5, y: 6 }, { x: 7, y: 8 }];
  r.storage.activeId = 'p3';
  r.storage.loadPayloadIntoApp({ image: 'data:image/png;base64,AAAA', layout: { lines: [{ points: [] }, { points: pts }] } });
  assert.equal(r.app.coordTable.shown, pts);
  assert.equal(r.app.coordTable.line, 1, 'listed against the line that owns them');
});

// An emptied editor (its project removed or closed) lets the selected-line bar leave through the app's own
// hide, its exit motion and easing space, never a bare display:none (user report: it vanished at once).
test('emptying the editor hides the selected-line bar through the app\'s animated hide', (t) => {
  let hides = 0;
  const { storage } = mountStorage(t, { app: { hideSelectionPanels() { hides++; } } });
  storage.newTemporary();
  assert.equal(hides, 1);
});

// With the bar's space still shutting, the picture holds and leaves only once the page is still (user report: the
// dust was cut where the space closed under it); the state is empty at once.
test('the emptied picture waits for the selected-line bar\'s space to shut, then collapses', async (t) => {
  let shut;
  const finished = new Promise((r) => { shut = r; });
  const { storage, app, canvas, viewport } = mountStorage(t, { app: { hideSelectionPanels: () => ({ finished }) } });
  storage.newTemporary();
  assert.equal(app.image, null, 'the editor is empty at once');
  assert.equal(canvas.width, 200, 'the picture holds while the bar leaves');
  assert.ok(viewport.classList.contains(HOLDING_CLASS));
  shut();
  await finished;
  await Promise.resolve();
  assert.equal(canvas.width, 0, 'then it leaves and the canvas collapses');
  assert.ok(!viewport.classList.contains(HOLDING_CLASS), 'and the card it held is free to show');
});

// A different server project loaded over this one empties the editor with its picture already decoded: the wait
// ends with that picture on the canvas, so no copy of the old one is taken (loadFlow.js beginLoad).
test('emptying for a decoded picture that replaces it at once copies no layer', async (t) => {
  let shut;
  const finished = new Promise((r) => { shut = r; });
  const { storage, app, doc } = mountStorage(t, { app: { hideSelectionPanels: () => ({ finished }) } });
  const made = [];
  const create = doc.createElement;
  doc.createElement = (tag) => { made.push(tag); return create(tag); };
  storage.newTemporary({ replacing: true });
  app.image = {};
  shut();
  await finished;
  await Promise.resolve();
  assert.deepEqual(made.filter((tag) => tag === 'canvas'), []);
});

// A project opened within the hold (a switch) has the canvas when the bar's space shuts: the old picture's exit
// is dropped, and so is the hold, which nothing else would lift off the viewport.
test('a picture that lands while the emptied one waits takes the canvas: nothing plays, the hold is lifted', async (t) => {
  let shut;
  const finished = new Promise((r) => { shut = r; });
  const { storage, app, canvas, viewport } = mountStorage(t, { app: { hideSelectionPanels: () => ({ finished }) } });
  storage.newTemporary();
  assert.ok(viewport.classList.contains(HOLDING_CLASS), 'the card is held out of sight while the picture waits');
  app.image = {};
  shut();
  await finished;
  await Promise.resolve();
  assert.equal(canvas.width, 200, 'the new picture\'s canvas is not collapsed under it');
  assert.ok(!viewport.classList.contains(HOLDING_CLASS), 'and the hold does not outlive the wait');
});

test('an emptying that waits is superseded by a later one: its exit never plays over the settled editor', async (t) => {
  let shut;
  const finished = new Promise((r) => { shut = r; });
  let bar = { finished };
  let redraws = 0;
  const { storage, rearm, canvas } = mountStorage(t, { app: { hideSelectionPanels: () => bar } });
  storage.app.renderer.redraw = () => { redraws++; };
  storage.newTemporary();
  rearm();
  bar = null;   // the bar already gone: the second emptying plays at once
  storage.newTemporary();
  assert.deepEqual([canvas.width, redraws], [0, 1], 'the later emptying settled the canvas');
  rearm();   // a picture opened and closed since would be on the canvas the stale exit paints over
  storage.app.image = null;
  shut();
  await finished;
  await Promise.resolve();
  assert.deepEqual([canvas.width, redraws], [200, 1], 'the older one, its turn passed, touches nothing');
});

// The view's state is reset at the clear, its paint deferred: a picture landing within the hold (a recolour
// keeping its zoom among them) never takes the emptied one's stale scale.
test('emptying resets the view\'s scale at once; a picture landing in the hold keeps the scale it set', async (t) => {
  let shut;
  const finished = new Promise((r) => { shut = r; });
  const { storage, app } = mountStorage(t, { app: { hideSelectionPanels: () => ({ finished }) } });
  Object.assign(app, { scale: 3, renderedScale: 3 });
  storage.newTemporary();
  assert.deepEqual([app.scale, app.renderedScale], [1, null], 'reset as the editor empties');
  Object.assign(app, { image: {}, scale: 2 });   // the new picture's own fit
  shut();
  await finished;
  await Promise.resolve();
  assert.equal(app.scale, 2, 'the landed picture\'s scale is not reset under it');
});

test('a saved zoom that is the frame\'s fit reopens as the fit, so it follows the room as the page settles', (t) => {
  const r = rigWithDecode(t);
  let fitted = 0;
  Object.assign(r.app.zoomPan, { fitScale: () => 2.001, fitToWindow() { fitted++; } });
  r.storage.activeId = 'p1';
  r.storage.loadPayloadIntoApp(saved('data:image/png;base64,AAAA'), { landing: true });
  assert.equal(fitted, 1, 'refitted rather than set');
  assert.equal(r.app.zoomPan.zoom, undefined, 'the saved number is not applied');
});

test('a saved number is the user\'s own zoom, kept even an unscrolled shade past the fit; a fit saved as none refits', (t) => {
  const r = rigWithDecode(t);
  let fitted = 0;
  Object.assign(r.app.zoomPan, { fitScale: () => 1.8, fitToWindow() { fitted++; } });
  r.storage.activeId = 'p1';
  r.storage.loadPayloadIntoApp({ image: 'data:image/png;base64,AAAA', layout: { zoom: 2, lines: [] } }, { landing: true });
  assert.equal(r.app.zoomPan.zoom, 2, 'within a quarter of the fit and unscrolled, still the user\'s choice');
  assert.equal(fitted, 0);
  r.storage.loadPayloadIntoApp({ image: 'data:image/png;base64,AAAA', layout: { lines: [] } }, { landing: true });
  assert.equal(fitted, 1, 'no zoom saved: it was at its fit, and takes the room it has now');
});

// Project A sat at its fit (0.5); project B was saved at a chosen zoom of that same number.
test('a project restored at a chosen zoom does not inherit the last picture\'s fit', (t) => {
  const r = rigWithDecode(t);
  r.app.zoomPan.fitShown = 2;
  r.storage.activeId = 'p2';
  r.storage.loadPayloadIntoApp(saved('data:image/png;base64,AAAA'), { landing: true });
  assert.equal(r.app.zoomPan.zoom, 2, 'the chosen zoom is restored');
  assert.equal(r.app.zoomPan.fitShown, null, 'and is no fit: the next room change leaves it alone, and it is saved as a number');
});
