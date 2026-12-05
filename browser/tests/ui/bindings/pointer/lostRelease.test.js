// A canvas gesture whose mouseup never reached the page (js/ui/bindings/pointer/controller.js): the first move
// with no button held, or the window losing focus, ends it where it stands instead of dragging on.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createStubElement, installDom } from '../../../helpers/dom.js';

const win = createStubElement('window', { innerWidth: 800, innerHeight: 600 });
const doc = installDom({}, { window: win });
doc.register('canvas-viewport', createStubElement('div'));
const { PointerController } = await import('../../../../js/ui/bindings/pointer/controller.js');

const app = {
  image: {}, isDrawing: false, isPanning: false, scale: 1, compareReadOnly: () => false, findLineAt: () => -1,
  canvas: createStubElement('canvas', { width: 100, height: 100, getBoundingClientRect: () => ({ left: 0, top: 0, width: 100, height: 100 }) }),
};
new PointerController(app).wirePanDrag();
const move = (buttons) => doc.dispatch('mousemove', { clientX: 20, clientY: 20, buttons, shiftKey: false });

test('a pan whose release was lost ends on the next move with no button down', () => {
  app.isPanning = true;
  move(4);
  assert.equal(app.isPanning, true, 'a held middle button keeps panning');
  move(0);
  assert.equal(app.isPanning, false, 'no button held: the lost release is taken now');
});

test('the window losing focus mid-gesture ends it; with nothing in flight a blur does nothing', () => {
  app.isPanning = true;
  win.dispatch('blur');
  assert.equal(app.isPanning, false);
  app.canvas.style.cursor = 'grab';
  win.dispatch('blur');
  assert.equal(app.canvas.style.cursor, 'grab');
});
