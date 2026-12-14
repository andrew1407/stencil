// A peer's edit landing while a toolbar drag previews over the canvas (core/app/dragPreview.js,
// core/remote/peerLayout.js): the preview is taken back first, so the peer's change is adopted on
// the real state and survives the pointer leaving; the drag previews again on the new state.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDom } from '../../helpers/dom.js';

installDom({ autoCreateById: true }, {
  location: { hash: '', pathname: '/', search: '' }, history: { replaceState: () => {} },
});
const { DrawingApp } = await import('../../../js/core/drawingApp.js');
const { createEditorState } = await import('../../../js/core/editorState.js');
const { HistoryStack, editorMemento } = await import('../../../js/core/historyStack.js');
const { SettingsController } = await import('../../../js/core/settings/controller.js');
const { ImageModel } = await import('../../../js/core/image/model.js');
const { applyPeerLayout } = await import('../../../js/core/remote/peerLayout.js');
const { adoptServerFilter } = await import('../../../js/ui/canvas/serverLayoutPaint.js');
const { createDragPreview, PREVIEW } = await import('../../../js/core/app/dragPreview.js');

const line = (y) => ({ points: [{ x: 10, y }, { x: 60, y }], color: '#ff0000' });

const makeApp = () => {
  const app = Object.create(DrawingApp.prototype);
  Object.assign(app, createEditorState(), {
    image: { width: 100, height: 80 }, originalImage: { width: 100, height: 80 }, canvas: { width: 100, height: 80 }, lines: [line(10)],
    cropRect: { x: 0, y: 0, width: 100, height: 80 }, rotationQuarters: 0, history: new HistoryStack(),
    renderer: { redraw() {}, effectiveCompareMode: () => 'none' },
    storage: { saveSoon() {} }, remoteSync: { scheduleRemoteSync() {} },
    coordTable: { update() {} }, strokeFx: { cancel() {} },
  });
  app.imageModel = new ImageModel(app);
  app.settings = new SettingsController(app);
  app.history.reset(editorMemento(app));
  return app;
};
const remoteOf = (app) => ({
  adoptServerPageFormat() {}, adoptServerFormulas() {}, adoptServerFilter: (l) => adoptServerFilter(app, l),
});
const layoutOf = (app, over = {}) => ({
  imageWidth: 100, imageHeight: 80, lines: app.lines, imageFilter: app.imageFilter, filterColor: app.filterColor,
  cropRect: { x: 0, y: 0, w: 100, h: 80 }, rotationQuarters: 0, ...over,
});


test('a peer\'s new line landing mid-preview survives the pointer leaving the canvas', () => {
  const app = makeApp();
  const preview = createDragPreview(app, PREVIEW.clearLines());
  preview.show();
  assert.equal(app.lines.length, 0);
  applyPeerLayout(app, layoutOf(app, { lines: [line(10), line(30)] }), remoteOf(app));
  assert.equal(preview.shown, false, 'the incoming change ended the preview');
  preview.hide();
  assert.equal(app.lines.length, 2, 'the peer\'s lines are kept, not the snapshot');
  assert.equal(app.history.history.at(-1).lines.length, 2, 'the step it records is the peer\'s, over the real lines');
  preview.show();
  assert.equal(app.lines.length, 0, 'the drag previews again, on the new state');
  preview.hide();
  assert.equal(app.lines.length, 2);
});

test('a peer\'s filter landing mid-preview of another filter is the one left on screen', () => {
  const app = makeApp();
  const preview = createDragPreview(app, PREVIEW.setting('imageFilter', 'sepia'));
  preview.show();
  applyPeerLayout(app, layoutOf(app, { imageFilter: 'bw' }), remoteOf(app));
  preview.cancel();
  assert.equal(app.imageFilter, 'bw');
});
