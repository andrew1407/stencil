// A toolbar action previewed while a drag hovers the canvas (js/core/app/dragPreview.js): show
// changes the editor, hide puts back exactly what was there, history is never touched by a
// preview, a commit restores first so the action records exactly one step, and nothing persists.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createDragPreview, endDragPreview, peekStep, pushWaitsForPreview, PREVIEW } from '../../../js/core/app/dragPreview.js';
import { HistoryStack, editorMemento } from '../../../js/core/historyStack.js';

const line = (x) => ({ points: [{ x, y: x }, { x: x + 1, y: x + 1 }] });
const fakeApp = () => {
  const calls = { saves: 0, pushes: 0, redraws: 0, fits: 0, anchors: [] };
  const app = {
    calls, lines: [line(1)], currentLine: null, selectedLineIdx: 0, selectedLines: [0], coordLineIdx: 0,
    imageFilter: 'none', filterColor: '#7c3aed', compareMode: 'none', showPoints: true, showLines: true,
    cropRect: { x: 0, y: 0, width: 100, height: 50 }, rotationQuarters: 0, mirrored: false, pageFit: 'whole',
    originalImage: { width: 100, height: 50 }, image: {}, history: new HistoryStack(),
    settings: { preview: (k, v) => { app[k] = v; } },
    renderer: { redraw: () => { calls.redraws += 1; } },
    storage: { saveSoon: Object.assign(() => { calls.saves += 1; }, { flush() {} }) },
    remoteSync: { scheduleRemoteSync: () => { calls.pushes += 1; } },
    zoomPan: { viewAnchor: () => ({ scale: 2, fit: false, x: 5, y: 5 }), restoreAnchor: (a) => calls.anchors.push(a),
      fitToWindow: () => { calls.fits += 1; } },
    imageModel: {
      restoreView(m) {
        const same = m.rotationQuarters === app.rotationQuarters && !!m.mirrored === app.mirrored;
        Object.assign(app, { rotationQuarters: m.rotationQuarters ?? 0, mirrored: !!m.mirrored });
        return !same;
      },
      rotateImage(dir, { preview }) {
        assert.equal(preview, true);
        for (const l of app.lines) for (const p of l.points) p.x = -p.x;
        app.rotationQuarters = (app.rotationQuarters + dir + 4) % 4;
      },
      flipImage() { app.mirrored = !app.mirrored; },
    },
  };
  return app;
};
const historyOf = (h) => JSON.stringify({ step: h.historyStep, steps: h.history.map((s) => s.lines?.length) });

test('a turn previewed over the canvas comes back exactly as it was, lines untouched in place', () => {
  const app = fakeApp();
  const lines = app.lines;
  const before = JSON.stringify(lines);
  const p = createDragPreview(app, PREVIEW.turn(1));
  p.show();
  assert.equal(app.rotationQuarters, 1);
  assert.notEqual(app.lines, lines, 'the preview turns a copy');
  assert.equal(JSON.stringify(lines), before);
  p.hide();
  assert.equal(app.lines, lines);
  assert.equal(app.rotationQuarters, 0);
  assert.deepEqual(app.calls.anchors.at(-1), { scale: 2, fit: false, x: 5, y: 5 }, 'the zoom snaps back');
  assert.equal(app.selectedLineIdx, 0);
});

test('enter, leave, enter again: each show snapshots afresh and each hide restores', () => {
  const app = fakeApp();
  const p = createDragPreview(app, PREVIEW.flip());
  for (let i = 0; i < 3; i++) {
    p.show();
    p.show();
    assert.equal(app.mirrored, true);
    assert.equal(p.shown, true);
    p.hide();
    assert.equal(app.mirrored, false);
    assert.equal(p.shown, false);
  }
});

test('clear all lines previews an empty canvas and the cancel leaves history untouched', () => {
  const app = fakeApp();
  app.history.reset(editorMemento(app), 0);
  const was = historyOf(app.history);
  const p = createDragPreview(app, PREVIEW.clearLines());
  p.show();
  assert.deepEqual(app.lines, []);
  assert.equal(app.selectedLineIdx, -1);
  p.cancel();
  assert.equal(app.lines.length, 1);
  assert.equal(app.selectedLineIdx, 0);
  assert.equal(historyOf(app.history), was);
  assert.equal(app.calls.saves, 0);
});

test('a drop restores the snapshot first, then the action records exactly one step', () => {
  const app = fakeApp();
  app.history.reset(editorMemento(app), 0);
  const p = createDragPreview(app, PREVIEW.clearLines());
  p.show();
  let seen = null;
  p.commit(() => {
    seen = app.lines.length;
    app.lines = [];
    app.history.push(editorMemento(app));
  });
  assert.equal(seen, 1, 'the action runs on the real state, not the preview');
  assert.equal(app.history.history.length, 2);
  assert.equal(app.history.historyStep, 1);
});

test('undo and redo preview the neighbouring step and leave the cursor where it was', () => {
  const app = fakeApp();
  app.history.reset(editorMemento(app), 0);
  app.lines = [line(1), line(2)];
  app.history.push(editorMemento(app));
  const was = historyOf(app.history);
  const undo = createDragPreview(app, PREVIEW.history(-1));
  undo.show();
  assert.equal(app.lines.length, 1);
  assert.equal(historyOf(app.history), was);
  undo.hide();
  assert.equal(app.lines.length, 2);
  assert.equal(peekStep(app.history, 1), null, 'nothing to redo');
  assert.equal(historyOf(app.history), was);
});

test('a setting previews and hides back', () => {
  const app = fakeApp();
  const p = createDragPreview(app, PREVIEW.setting('imageFilter', 'sepia'));
  p.show();
  assert.equal(app.imageFilter, 'sepia');
  p.hide();
  assert.equal(app.imageFilter, 'none');
});

test('persistence is held while shown: saves are dropped, a push waits and runs after the restore', () => {
  const app = fakeApp();
  const p = createDragPreview(app, PREVIEW.setting('showLines', false));
  p.show();
  assert.equal(app.previewHeld, true);
  assert.equal(pushWaitsForPreview(app), true);
  assert.equal(app.calls.pushes, 0);
  p.hide();
  assert.equal(app.previewHeld, false);
  assert.equal(app.calls.pushes, 1, 'the push that waited is re-armed');
  assert.equal(pushWaitsForPreview(app), false);
});

test('a drop with keep (the fit) leaves what is shown and lets the action persist it', () => {
  const app = fakeApp();
  const p = createDragPreview(app, PREVIEW.setting('compareMode', 'original'));
  p.show();
  let acted = 0;
  p.commit(() => { acted += 1; }, { keep: true });
  assert.equal(app.compareMode, 'original', 'kept, not restored');
  assert.equal(acted, 1);
  assert.equal(app.previewHeld, false);
});

test('a change from outside ends the preview first; lines replaced behind it are never overwritten', () => {
  const app = fakeApp();
  const p = createDragPreview(app, PREVIEW.clearLines());
  p.show();
  endDragPreview(app);
  assert.equal(p.shown, false);
  assert.equal(app.lines.length, 1, 'taken back silently before the change lands');
  assert.equal(app.previewHeld, false);
  p.show();
  const theirs = [line(7), line(8), line(9)];
  app.lines = theirs;   // a path that never called endDragPreview
  p.hide();
  assert.equal(app.lines, theirs);
});

test('a second preview shown ends the first, so neither snapshot holds the other\'s state', () => {
  const app = fakeApp();
  const before = JSON.stringify(app.lines);
  const first = createDragPreview(app, PREVIEW.clearLines());
  const second = createDragPreview(app, PREVIEW.turn(1));
  first.show();
  second.show();
  assert.equal(first.shown, false);
  assert.equal(app.previewHeld, true, 'saves stay held while the second is up');
  first.hide();
  assert.equal(app.lines.length, 1, 'the first, already ended, puts nothing back');
  second.hide();
  assert.equal(JSON.stringify(app.lines), before);
  assert.equal(app.rotationQuarters, 0);
  assert.equal(app.previewHeld, false);
});
