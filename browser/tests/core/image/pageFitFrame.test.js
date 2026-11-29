// js/core/image/model.js under a page fit: the crop fit frames a fresh image to the page's aspect,
// every other fit keeps the whole picture; a fit switch re-frames only a crop still at its default,
// lines kept on the picture, and pushes no undo step (a fit is not an edit, contract stc §3).
import { test } from 'node:test';
import assert from 'node:assert/strict';

const makeCanvas = () => ({ width: 0, height: 0, getContext: () => ({ translate() {}, rotate() {}, scale() {}, drawImage() {} }) });
globalThis.document = { getElementById: () => null, createElement: (tag) => (tag === 'canvas' ? makeCanvas() : {}) };
const { ImageModel } = await import('../../../js/core/image/model.js');

// A 460 × 460 square on A3: the crop fit cuts it to 325 × 460 (A3's √2), x 67 off each side.
const makeApp = (over = {}) => {
  const rec = { pushes: 0, settles: 0 };
  const app = {
    rec, originalImage: { width: 460, height: 460 }, rotationQuarters: 0, mirrored: false,
    pageSize: 'A3', customPageWidth: 21, customPageHeight: 29.7, pageFit: 'crop',
    lines: [], canvas: { width: 0, height: 0 }, image: null,
    history: { push() { rec.pushes++; } },
    zoomPan: { fitToWindow() { rec.settles++; } }, renderer: { redraw() {} }, storage: { saveSoon() {} },
    remoteSync: { scheduleRemoteSync() {} }, updateInfo() {}, updateButtons() {}, updateCoordStatus() {}, hideSelectionPanels() {}, coordTable: { update() {} },
    ...over,
  };
  app.imageModel = new ImageModel(app);
  return app;
};
const CROPPED = { x: 67, y: 0, width: 325, height: 460 }, WHOLE = { x: 0, y: 0, width: 460, height: 460 };

test('a fresh image: the crop fit cuts it to the page, every other fit keeps it whole', () => {
  assert.deepEqual(makeApp().imageModel.defaultCropRect(), CROPPED);
  for (const pageFit of ['fitPortrait', 'fitLandscape', 'placePortrait', 'placeLandscape'])
    assert.deepEqual(makeApp({ pageFit }).imageModel.defaultCropRect(), WHOLE, pageFit);
});

test('a fit switch re-frames the default crop, the lines kept on the picture, with no undo step', () => {
  const app = makeApp({ cropRect: { ...CROPPED }, lines: [{ points: [{ x: 100, y: 100 }, { x: 200, y: 300 }] }] });
  app.pageFit = 'placePortrait';
  app.imageModel.followPageFit('crop');
  assert.deepEqual(app.cropRect, WHOLE);
  assert.deepEqual([app.canvas.width, app.canvas.height], [460, 460]);
  assert.deepEqual(app.lines[0].points, [{ x: 167, y: 100 }, { x: 267, y: 300 }]);
  assert.equal(app.rec.pushes, 0, 'a fit is not an edit');
  app.pageFit = 'crop';
  app.imageModel.followPageFit('placePortrait');
  assert.deepEqual(app.cropRect, CROPPED);
  assert.deepEqual(app.lines[0].points, [{ x: 100, y: 100 }, { x: 200, y: 300 }]);
});

test('between two whole-picture fits, or over a hand-made crop, nothing moves', () => {
  const whole = makeApp({ cropRect: { ...WHOLE }, pageFit: 'placeLandscape' });
  assert.equal(whole.imageModel.reframe('fitPortrait'), false);
  const hand = makeApp({ cropRect: { x: 10, y: 10, width: 290, height: 390 }, pageFit: 'placePortrait' });
  assert.equal(hand.imageModel.reframe('crop'), false);
  assert.deepEqual(hand.cropRect, { x: 10, y: 10, width: 290, height: 390 });
});
