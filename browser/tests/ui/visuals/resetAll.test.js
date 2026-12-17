// Visuals ▸ Reset All (ui/visuals/modal.js): asked first, and a yes puts the top menu look back with the rest.
// Desktop twin: SettingsDialog::askResetVisuals.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installVisualsDom, mountVisuals } from '../../helpers/visualsModalRig.js';

const doc = installVisualsDom();
const { MOTION_MODES } = await import('../../../js/ui/motion/motionPrefs.js');
const { TOOLBAR_LAYOUT_KEY, loadToolbarLayout, saveToolbarLayout, isDefaultToolbarLayout } =
  await import('../../../js/core/settings/toolbarLayout.js');
const { TOOLBAR_ITEM_IDS } = await import('../../../js/ui/toolbar/arrange.js');

const edited = () => {
  const layout = loadToolbarLayout(TOOLBAR_ITEM_IDS);
  layout.sections[0].title = 'Mine';
  saveToolbarLayout(layout, TOOLBAR_ITEM_IDS);
  assert.ok(localStorage.getItem(TOOLBAR_LAYOUT_KEY), 'the edit is stored');
};
const clickReset = async () => { doc.getElementById('vs-reset').dispatch('click'); await new Promise(setImmediate); };

test('Reset All asks first; a cancel leaves the top menu look as it was', async () => {
  const { app } = await mountVisuals(doc, MOTION_MODES);
  const asked = [];
  app.confirm = async (msg, opts) => { asked.push(opts.title); return false; };
  edited();
  await clickReset();
  assert.deepEqual(asked, ['Reset visuals']);
  assert.ok(!isDefaultToolbarLayout(loadToolbarLayout(TOOLBAR_ITEM_IDS), TOOLBAR_ITEM_IDS));
});

test('a confirmed Reset All puts the top menu look back to the default', async () => {
  const { app } = await mountVisuals(doc, MOTION_MODES);
  app.confirm = async () => true;
  edited();
  await clickReset();
  assert.equal(localStorage.getItem(TOOLBAR_LAYOUT_KEY), null, 'the default is stored as no key');
  assert.ok(isDefaultToolbarLayout(loadToolbarLayout(TOOLBAR_ITEM_IDS), TOOLBAR_ITEM_IDS));
});

test('Reset All is off while it would change nothing, and wakes once anything leaves its default', async () => {
  const { atDefaults, wireResetState, motionDefaults } = await import('../../../js/ui/visuals/resetAll.js');
  const { defaultAccent } = await import('../../../js/ui/skin/defaults.js');
  const { setMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');
  setMotionPrefs(Object.fromEntries(motionDefaults()));
  const defaults = { color: '#FFFF00', thickness: 2 };
  const app = { color: '#ffff00', thickness: 2, accent: defaultAccent(), customAccent: null, accents: { themeMode: 'system' } };
  const row = { at: true, isDefault() { return this.at; } };
  const listeners = {};
  const overlay = { addEventListener: (type, fn) => { listeners[type] = fn; } };
  const btn = { disabled: false };
  const sync = wireResetState(overlay, btn, () => atDefaults(app, defaults, [row]));
  sync();
  assert.equal(btn.disabled, true, 'every value at its default, the hex case aside');
  app.thickness = 3;
  listeners.change();
  await null;
  assert.equal(btn.disabled, false, 'an edit in the window wakes it');
  app.thickness = 2;
  row.at = false;
  sync();
  assert.equal(btn.disabled, false, 'a row of its own off its default wakes it too');
  row.at = true;
  app.customAccent = '#123456';
  sync();
  assert.equal(btn.disabled, false, 'and so does a custom accent');
  app.customAccent = null;
  sync();
  assert.equal(btn.disabled, true);
  // The Appearance row: Light or Dark is off the default System (user report: Reset All stayed off).
  for (const mode of ['light', 'dark']) {
    app.accents.themeMode = mode;
    sync();
    assert.equal(btn.disabled, false, `a ${mode} appearance wakes it`);
  }
});

test('a confirmed Reset All puts the appearance back to System', async () => {
  const { app } = await mountVisuals(doc, MOTION_MODES);
  app.confirm = async () => true;
  const set = [];
  app.accents.themeMode = 'dark';
  app.accents.setThemeMode = (mode) => { set.push(mode); app.accents.themeMode = mode; };
  await clickReset();
  assert.deepEqual(set, ['system']);
});

test('the reset runs once, whether the confirm ran it as beforeClose or the yes did after', async () => {
  const { resetAsk } = await import('../../../js/ui/visuals/resetAll.js');
  let runs = 0;
  const [[, opts], resetOnce] = resetAsk(() => { runs += 1; });
  opts.beforeClose();
  resetOnce();
  assert.equal(runs, 1);
});
