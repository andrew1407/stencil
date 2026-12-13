// The toolbar's trash button (js/ui/bindings/controls/toolbarButtons.js) over a real Storage: clearing a
// temporary editor asks first, and an incognito one stays incognito — a plain reset would end it.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { mountStorage } from '../../../helpers/storageRig.js';

const mount = async (t) => {
  const rig = { asked: [], yes: true };
  const { doc, app, storage } = mountStorage(t, { image: false, app: {
    activeProjectId: null, confirm: async (msg) => { rig.asked.push(msg); return rig.yes; },
  } });
  const { wireToolbarButtons } = await import('../../../../js/ui/bindings/controls/toolbarButtons.js');
  wireToolbarButtons(app);
  const press = async () => { for (const fn of doc.getElementById('clear-storage').listeners.click) await fn({}); };
  return Object.assign(rig, { storage, press });
};

test('the trash button clears an incognito editor without leaving incognito', async (t) => {
  const rig = await mount(t);
  rig.storage.incognito = true;
  await rig.press();
  assert.deepEqual(rig.asked, ['Clear this editor (image + lines)?']);
  assert.deepEqual([rig.storage.incognito, rig.storage.temporary, rig.storage.activeId], [true, true, null]);
});

test('a plain temporary editor clears to a plain one, and a declined confirm clears nothing', async (t) => {
  const rig = await mount(t);
  await rig.press();
  assert.equal(rig.storage.incognito, false);
  const resets = [];
  rig.storage.newTemporary = (opts) => resets.push(opts);
  rig.yes = false;
  await rig.press();
  assert.deepEqual([rig.asked.length, resets], [2, []]);
});
