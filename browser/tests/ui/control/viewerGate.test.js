// js/ui/control/viewerGate.js: while a viewer guest (contract §6b) shows its host's project, every editing
// control greys with the view-only reason; once the lock lifts each gets its own reason back and every
// area runs again, so its own gate decides it.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { viewerGates } from '../../../js/ui/control/viewerGate.js';
import { VIEW_ONLY } from '../../../js/core/app/viewerLock.js';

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
