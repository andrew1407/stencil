// The gated controls (js/ui/control/state.js setGate / gateOff, viewerGate.js): each area writes a control's
// `disabled` into the view-model and paints it, and a reader asks the model, so a control the DOM was left holding
// enabled stays off where the model says so. While a viewer guest (contract §6b) shows its host's project, every
// editing control greys with the view-only reason; once the lock lifts each gets its own reason back.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';
import { viewerGates } from '../../../js/ui/control/viewerGate.js';
import { VIEW_ONLY } from '../../../js/core/app/viewerLock.js';

const domDoc = installDom({ autoCreateById: true }, { window: { addEventListener() {} } });
const { setGate, gateOff, updateButtons } = await import('../../../js/ui/control/state.js');
const { hotkeyActions } = await import('../../../js/ui/bindings/keys/hotkeyActions.js');
const { makeControlApp } = await import('../../helpers/controlStateRig.js');
domDoc.querySelectorAll = () => [];

test('undo and redo ship off, as the markup has them, until a sweep decides', () => {
  const app = {};
  assert.equal(gateOff(app, 'undo'), true);
  assert.equal(gateOff(app, 'redo'), true);
  assert.equal(gateOff(app, 'crop-image'), false, 'a control no area gated answers its fallback');
  assert.equal(gateOff(app, 'crop-image', true), true);
  assert.equal(gateOff(null, 'undo'), false, 'no editor, no model');
});

test('setGate records the state per editor and paints it on the control', () => {
  const [a, b] = [{}, {}];
  const btn = domDoc.getElementById('crop-image');
  setGate(a, 'crop-image', true);
  assert.equal(btn.disabled, true);
  assert.equal(gateOff(a, 'crop-image'), true);
  assert.equal(gateOff(b, 'crop-image'), false, 'another editor has its own model');
  setGate(a, 'crop-image', 0);
  assert.equal(btn.disabled, false);
  setGate(a, 'no-such-control', true, { getElementById: () => null });
  assert.equal(gateOff(a, 'no-such-control'), true, 'recorded without a node to paint');
});

test('a sweep feeds the model: undo opens with history and the hotkey reads the model, not the button', () => {
  let undone = 0;
  const app = makeControlApp({ image: { width: 10, height: 10 }, history: { canUndo: () => true, canRedo: () => false },
    undo: () => { undone++; } });
  updateButtons(app);
  assert.equal(gateOff(app, 'undo'), false);
  assert.equal(gateOff(app, 'redo'), true);
  const keys = hotkeyActions(app).HK_HANDLERS;
  domDoc.getElementById('undo').disabled = true;   // a stale DOM face does not decide
  keys.undo();
  assert.equal(undone, 1);
  setGate(app, 'undo', true);
  domDoc.getElementById('undo').disabled = false;
  keys.undo();
  assert.equal(undone, 1, 'the model holds it off');
});

test('the viewer lock writes through the model when the sweep hands it the setter', () => {
  const app = { remoteLink: { address: 'https://abcd1234.pair.invalid' }, pairing: { viewing: () => true } };
  const nodes = new Map();
  const doc = { getElementById: (id) => nodes.get(id) ?? nodes.set(id, createStubElement('button')).get(id) };
  const writes = [];
  viewerGates(app, () => {}, doc, (id, off) => writes.push([id, off]));
  assert.ok(writes.length > 5 && writes.every(([, off]) => off === true));
  assert.ok(writes.some(([id]) => id === 'undo'));
  const lockedIds = writes.map(([id]) => id);
  writes.length = 0;
  app.pairing.viewing = () => false;
  viewerGates(app, () => {}, doc, (id, off) => writes.push([id, off]));
  assert.deepEqual(writes, lockedIds.map((id) => [id, false]), 'lifting the lock writes each one back on, through the model');
  assert.ok([...nodes.values()].every((n) => n.dataset.viewerReason === undefined && n.dataset.disabledReason === undefined));
});

const el = (reason) => ({ disabled: false, dataset: reason ? { disabledReason: reason } : {} });

test('the lock greys every editing control with its reason, and lifting it gives each its own back', async () => {
  const els = { 'crop-image': el('Open an image first'), undo: el(''), 'description-btn': el('Save the project first') };
  const doc = { getElementById: (id) => els[id] ?? null };
  let viewing = true;
  const app = { remoteLink: { address: 'https://abcd1234.pair.invalid' }, pairing: { viewing: () => viewing } };
  let swept = 0;
  viewerGates(app, () => { swept++; }, doc);
  for (const e of Object.values(els)) {
    assert.equal(e.disabled, true);
    assert.equal(e.dataset.disabledReason, VIEW_ONLY);
  }
  viewerGates(app, () => { swept++; }, doc);
  assert.equal(els['crop-image'].dataset.viewerReason, 'Open an image first', 'a second pass keeps the first reason');
  viewing = false;
  viewerGates(app, () => { swept++; }, doc);
  assert.equal(els['crop-image'].dataset.disabledReason, 'Open an image first');
  assert.equal(els.undo.dataset.disabledReason, undefined, 'none before, none after');
  assert.equal(els['crop-image'].disabled, false);
  await Promise.resolve();
  assert.equal(swept, 1, 'every area runs again once');
  viewerGates(app, () => { swept++; }, doc);
  await Promise.resolve();
  assert.equal(swept, 1, 'no lock, nothing to do');
});

test('no pairing, or an editor, locks nothing', () => {
  const els = { undo: el('') };
  const doc = { getElementById: (id) => els[id] ?? null };
  viewerGates({ remoteLink: null }, () => {}, doc);
  viewerGates({ remoteLink: null, pairing: { viewing: () => false } }, () => {}, doc);
  assert.equal(els.undo.disabled, false);
});
