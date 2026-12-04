// A double-click on the canvas fits the picture (ui/bindings/viewport/fitOnDoubleClick.js): not while drawing,
// not on a control, not with nothing loaded.
import test from 'node:test';
import assert from 'node:assert/strict';
import { shouldFitOnDoubleClick, wireFitOnDoubleClick } from '../../../../js/ui/bindings/viewport/fitOnDoubleClick.js';
import { installDom, createStubElement } from '../../../helpers/dom.js';

const on = (control) => ({ closest: () => (control ? {} : null) });

test('it fits only a shown picture, outside drawing and off the controls', () => {
  assert.equal(shouldFitOnDoubleClick({ image: {}, isDrawing: false }, on(false)), true);
  assert.equal(shouldFitOnDoubleClick({ image: {}, isDrawing: true }, on(false)), false, 'each click places a point');
  assert.equal(shouldFitOnDoubleClick({ image: null, isDrawing: false }, on(false)), false);
  assert.equal(shouldFitOnDoubleClick({ image: {}, isDrawing: false }, on(true)), false, 'a control keeps its own');
});

test('the viewport answers a double-click with the fit button\'s fit', () => {
  const handlers = {};
  const vp = { addEventListener: (type, fn) => { handlers[type] = fn; } };
  let fits = 0;
  const app = { image: {}, isDrawing: false, zoomPan: { zoomToFit: () => fits++ } };
  wireFitOnDoubleClick(app, vp);
  const ev = { button: 0, target: on(false), preventDefault() {} };
  handlers.dblclick(ev);
  assert.equal(fits, 1);
  handlers.dblclick({ ...ev, defaultPrevented: true });
  assert.equal(fits, 1, 'a line\'s double-click erased it: no fit');
  app.isDrawing = true;
  handlers.dblclick(ev);
  assert.equal(fits, 1, 'drawing: no fit');
});

test('Alt or the middle button fits wherever it lands, even while drawing', () => {
  const handlers = {};
  let fits = 0, prevented = 0;
  const app = { image: null, isDrawing: true, zoomPan: { zoomToFit: () => fits++ } };
  wireFitOnDoubleClick(app, { addEventListener: (type, fn) => { handlers[type] = fn; } });
  const ev = { target: on(true), preventDefault: () => { prevented++; } };
  handlers.dblclick({ ...ev, button: 0, altKey: true });
  handlers.dblclick({ ...ev, button: 1 });
  handlers.dblclick({ ...ev, button: 2, altKey: true });
  assert.deepEqual([fits, prevented], [2, 2]);
});

// The canvas and the viewport round it each answered the Alt double-click, so the picture was fitted twice.
test('an Alt double-click on the canvas fits once, through every pointer binding the canvas wears', async () => {
  const doc = installDom({}, { window: { innerWidth: 800, innerHeight: 600 } });
  try {
    const viewport = doc.register('canvas-viewport', createStubElement('div')) ?? doc.getElementById('canvas-viewport');
    let fits = 0;
    const app = { image: {}, isDrawing: false, compareReadOnly: () => false, zoomPan: { zoomToFit: () => fits++ },
      canvas: createStubElement('canvas', { width: 100, height: 100, getBoundingClientRect: () => ({ left: 0, top: 0, width: 100, height: 100 }) }) };
    const { PointerController } = await import('../../../../js/ui/bindings/pointer/controller.js');
    const { wireCanvasPointer } = await import('../../../../js/ui/bindings/canvasPointer.js');
    new PointerController(app).wirePanDrag();
    wireCanvasPointer(app);
    const ev = { button: 0, altKey: true, clientX: 10, clientY: 10, target: app.canvas, preventDefault() { this.defaultPrevented = true; } };
    app.canvas.dispatch('dblclick', ev);
    viewport.dispatch('dblclick', ev);   // the same event, bubbling
    assert.equal(fits, 1);
  } finally { doc.restore(); }
});
