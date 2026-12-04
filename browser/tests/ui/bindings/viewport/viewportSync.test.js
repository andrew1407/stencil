// The viewport's room follows every eased change frame by frame (js/ui/bindings/viewport/viewportSync.js): body's
// padding as a docked chat floats away or docks (user report: the bottom dock floated and the canvas snapped at the
// end), and the toolbar's fold; a transition's end or cancel stops the follow.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../../helpers/dom.js';
import { wireViewportSync } from '../../../../js/ui/bindings/viewport/viewportSync.js';

const rig = () => {
  let frames = [];
  const doc = installDom({}, {
    window: { addEventListener() {}, innerHeight: 900 },
    requestAnimationFrame: (fn) => { frames.push(fn); return frames.length; },
  });
  doc.register('canvas-viewport', createStubElement('div'));
  const fold = doc.register('controls-body', createStubElement('div'));
  let syncs = 0;
  wireViewportSync({ zoomPan: { syncRoom: () => { syncs++; } } });
  const step = () => { const due = frames; frames = []; for (const fn of due) fn(); };
  for (let i = 0; i < 3; i++) step();
  syncs = 0;
  return { doc, fold, step, syncs: () => syncs, pending: () => frames.length };
};

test('a docked chat\'s padding easing away is followed every frame until it ends', (t) => {
  const r = rig();
  t.after(() => r.doc.restore());
  r.doc.body.dispatch('transitionrun', { propertyName: 'padding-bottom' });
  for (let i = 0; i < 5; i++) r.step();
  assert.equal(r.syncs(), 5, 'one re-measure per frame of the slide');
  r.doc.body.dispatch('transitionend', { propertyName: 'padding-bottom' });
  assert.equal(r.syncs(), 6, 'the landing is measured');
  r.step();
  assert.equal(r.pending(), 0, 'the follow stops once the padding lands');
});

test('two paddings easing at once (dock to dock) follow until the last one lands', (t) => {
  const r = rig();
  t.after(() => r.doc.restore());
  r.doc.body.dispatch('transitionrun', { propertyName: 'padding-bottom' });
  r.doc.body.dispatch('transitionrun', { propertyName: 'padding-top' });
  r.step();
  r.doc.body.dispatch('transitioncancel', { propertyName: 'padding-bottom' });
  r.step();
  assert.ok(r.pending() > 0, 'still following the top padding');
  r.doc.body.dispatch('transitionend', { propertyName: 'padding-top' });
  r.step();
  assert.equal(r.pending(), 0);
});

test('the toolbar fold is followed, and a bubbled padding from another element is not', (t) => {
  const r = rig();
  t.after(() => r.doc.restore());
  r.doc.body.dispatch('transitionrun', { propertyName: 'padding-left', target: createStubElement('div') });
  r.step();
  assert.equal(r.syncs(), 0, 'an inner element\'s padding is not the page\'s room');
  r.doc.body.dispatch('transitionrun', { propertyName: 'grid-template-rows', target: r.fold });
  r.step(); r.step();
  assert.equal(r.syncs(), 2);
  r.doc.body.dispatch('transitionend', { propertyName: 'grid-template-rows', target: r.fold });
  r.step();
  assert.equal(r.pending(), 0);
});
