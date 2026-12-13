// Visuals ▸ Reset All over the rows that keep their own setting (js/ui/visuals/pairRow.js, notifyRow.js, fsRevealRow.js,
// rows.js): a yes puts each back, a new guest's access to Viewer among them; a no leaves every one as chosen.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installVisualsDom, mountVisuals } from '../../helpers/visualsModalRig.js';

const doc = installVisualsDom();
const { MOTION_MODES } = await import('../../../js/ui/motion/motionPrefs.js');
const { app, overlay } = await mountVisuals(doc, MOTION_MODES);
const clickReset = async () => { doc.getElementById('vs-reset').dispatch('click'); await new Promise(setImmediate); };

test('Reset All puts a new guest back to Viewer, the notices to their channel, the pause and the edge reveal to default', async () => {
  const { newGuestAccess, setNewGuestAccess } = await import('../../../js/core/settings/pairAccess.js');
  const { fsEdgeReveal, setFsEdgeReveal } = await import('../../../js/core/settings/fsReveal.js');
  const { loadVoiceSettings, saveVoiceSettings, SILENCE_MS_DEFAULT } = await import('../../../js/llm/voice/settings.js');
  const { DEFAULT_NOTIFY_CHANNEL, notifyChannel, setNotifyChannel } = await import('../../../js/core/settings/notifyChannel.js');
  const other = DEFAULT_NOTIFY_CHANNEL === 'toast' ? 'system' : 'toast';
  const choose = () => {
    setNewGuestAccess('edit');
    setFsEdgeReveal(false);
    saveVoiceSettings({ ...loadVoiceSettings(), silenceMs: SILENCE_MS_DEFAULT + 500 });
    setNotifyChannel(other);
  };
  const held = () => [newGuestAccess(), fsEdgeReveal(), Number(loadVoiceSettings().silenceMs), notifyChannel()];
  app.settings.setNotifyChannel = setNotifyChannel;
  choose();
  overlay.dispatch('change');
  await new Promise(setImmediate);
  assert.equal(doc.getElementById('vs-reset').disabled, false, 'a row of its own off its default wakes Reset All');
  app.confirm = async () => false;
  await clickReset();
  assert.deepEqual(held(), ['edit', false, SILENCE_MS_DEFAULT + 500, other], 'declined: every choice stands');
  app.confirm = async () => true;
  await clickReset();
  assert.deepEqual(held(), ['view', true, SILENCE_MS_DEFAULT, DEFAULT_NOTIFY_CHANNEL]);
  assert.equal(doc.getElementById('vs-pair-access').value, 'view', 'and the row shows it');
});

test('the Pairing row shows the stored access and stores a new choice; an unknown word is Viewer', async () => {
  const { newGuestAccess, setNewGuestAccess } = await import('../../../js/core/settings/pairAccess.js');
  const { wirePairRow } = await import('../../../js/ui/visuals/pairRow.js');
  const select = doc.getElementById('vs-pair-access');
  const row = wirePairRow({ querySelector: () => select });
  setNewGuestAccess('edit');
  row.populate();
  assert.deepEqual([select.value, row.isDefault()], ['edit', false]);
  select.value = 'view';
  select.dispatch('change');
  assert.deepEqual([newGuestAccess(), row.isDefault()], ['view', true]);
  select.value = 'owner';
  select.dispatch('change');
  assert.equal(newGuestAccess(), 'view', 'no word outside the contract\'s levels is stored');
});
