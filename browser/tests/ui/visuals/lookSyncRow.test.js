// Visuals ▸ Sync visuals across tabs (js/ui/visuals/lookSyncRow.js): off by default, the check stores the switch, follows
// it when another tab moves it, and Reset All leaves it.
import test from 'node:test';
import assert from 'node:assert/strict';
import { installVisualsDom, mountVisuals } from '../../helpers/visualsModalRig.js';

const doc = installVisualsDom();
const { MOTION_MODES } = await import('../../../js/ui/motion/motionPrefs.js');
const { lookSynced, storeLookSync, SHARED_LOOK_KEY } = await import('../../../js/core/settings/tabLook.js');
const { visualsModalInner } = await import('../../../js/ui/visuals/markup.js');
const { DEFAULTS } = await import('../../../js/ui/control/reset/defaults.js');
const { app, overlay } = await mountVisuals(doc, MOTION_MODES);
const box = doc.getElementById('vs-sync-look');

test('off by default, in the markup and to a double-click', () => {
  assert.match(visualsModalInner(), /<input type="checkbox" id="vs-sync-look">/);
  assert.equal(DEFAULTS['vs-sync-look'](), false);
  assert.equal(lookSynced(), false);
});

test('the check turns it on with this tab\'s drawing defaults, and off again', () => {
  box.checked = true; box.dispatch('change');
  assert.equal(lookSynced(), true);
  assert.equal(JSON.parse(localStorage.getItem(SHARED_LOOK_KEY)).color, app.color);
  box.checked = false; box.dispatch('change');
  assert.equal(lookSynced(), false);
});

test('moved elsewhere, the check restates it; Reset All leaves it on', async () => {
  storeLookSync(true, {});
  assert.equal(box.checked, true);
  app.thickness = 9;
  overlay.dispatch('change');
  doc.getElementById('vs-reset').dispatch('click');
  await new Promise(setImmediate);
  assert.equal(lookSynced(), true);
  assert.equal(JSON.parse(localStorage.getItem(SHARED_LOOK_KEY)).thickness, app.thickness, 'the reset reaches the synced tabs');
  storeLookSync(false);
  assert.equal(box.checked, false);
});
