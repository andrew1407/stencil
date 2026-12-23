// Each tab's own look over the browser-wide one (js/core/settings/tabLook.js): one localStorage, a sessionStorage a tab.
import test, { beforeEach } from 'node:test';
import assert from 'node:assert/strict';
import vm from 'node:vm';
import { readFileSync } from 'node:fs';
import { createMemoryStorage, installMemoryStorage } from '../../helpers/memoryStorage.js';
import * as look from '../../../js/core/settings/tabLook.js';
import { ACCENT_STORAGE_KEY } from '../../../js/core/settings/accents.js';
import { FS_REVEAL_KEY } from '../../../js/core/settings/fsReveal.js';
import { TOOLBAR_LAYOUT_KEY } from '../../../js/core/settings/toolbarLayout.js';
import { THEME_STORAGE_KEY } from '../../../js/ui/accent/controller.js';
import { SKIN_STORAGE_KEY } from '../../../js/ui/skin/stored.js';
import { MOTION_STORAGE_KEY } from '../../../js/ui/motion/motionPrefs.js';
import constants from '../../../../common/config/constants.json' with { type: 'json' };

const store = installMemoryStorage();
const openTab = () => createMemoryStorage();
const onTab = (tab, fn) => {
  Object.defineProperty(globalThis, 'sessionStorage', { value: tab, configurable: true, writable: true });
  return fn();
};
const boot = (tab) => onTab(tab, look.pinLook);
const theme = (tab) => onTab(tab, () => look.lookItem(THEME_STORAGE_KEY));
const pick = (tab, value) => onTab(tab, () => look.setLookItem(THEME_STORAGE_KEY, value));
beforeEach(() => store.clear());

test('the keys a tab keeps are the ones the modules store under, and the drawing fields cover the visual defaults', () => {
  assert.deepEqual([...look.LOOK_KEYS].sort(), [THEME_STORAGE_KEY, ACCENT_STORAGE_KEY, SKIN_STORAGE_KEY, MOTION_STORAGE_KEY,
    FS_REVEAL_KEY, TOOLBAR_LAYOUT_KEY].sort());
  for (const field of Object.keys(constants.DEFAULT_VISUALS)) assert.ok(look.DRAWING_LOOK.includes(field), field);
});

test('unsynced, the default: a choice stays in its tab, over a reload too, and a new tab starts from the last one', () => {
  store.setItem(THEME_STORAGE_KEY, 'light');
  const [one, two] = [openTab(), openTab()];
  boot(one); boot(two);
  assert.equal(look.lookSynced(), false);
  pick(one, 'dark');
  assert.deepEqual([theme(one), theme(two)], ['dark', 'light']);
  boot(two);
  assert.equal(theme(two), 'light', 'a reload keeps the tab\'s own');
  const three = openTab();
  boot(three);
  assert.equal(theme(three), 'dark');
  pick(one, null);
  assert.deepEqual([theme(one), theme(two), store.getItem(THEME_STORAGE_KEY)], [null, 'light', null]);
});

test('switching on makes this tab\'s look everyone\'s; switching off leaves each what it wears', () => {
  const [one, two] = [openTab(), openTab()];
  boot(one); boot(two);
  pick(one, 'dark'); pick(two, 'light');
  onTab(one, () => look.storeLookSync(true, { color: '#112233' }));
  assert.equal(store.getItem(THEME_STORAGE_KEY), 'dark', 'the last choice was the other tab\'s');
  assert.deepEqual(look.sharedLook(), { color: '#112233' });
  assert.equal(onTab(two, () => look.adoptLookItem(THEME_STORAGE_KEY)), true);
  assert.equal(onTab(two, () => look.adoptLookItem(THEME_STORAGE_KEY)), false, 'worn already');
  onTab(two, () => look.storeLookSync(false));
  assert.deepEqual([store.getItem(look.LOOK_SYNC_KEY), store.getItem(look.SHARED_LOOK_KEY)], [null, null]);
  pick(two, 'system');
  assert.deepEqual([theme(one), theme(two)], ['dark', 'system']);
});

test('the drawing defaults are told only while synced, only the fields that moved, the point color with the line\'s', () => {
  const app = { color: '#ff0000', pointColor: '#00ff00', thickness: 5, showLines: true };
  look.shareDrawing(app, 'thickness');
  assert.equal(store.getItem(look.SHARED_LOOK_KEY), null);
  onTab(openTab(), () => look.storeLookSync(true));
  look.shareDrawing(app, 'showLines');
  assert.deepEqual(look.sharedLook(), {}, 'a view toggle is no look');
  look.shareDrawing(app, 'color');
  assert.deepEqual(look.sharedLook(), { color: '#ff0000', pointColor: '#00ff00' });
});

test('blocked or junk storage reads as unsynced and never throws at boot', () => {
  boot(createMemoryStorage({ [look.TAB_LOOK_KEY]: '{junk' }));
  boot(createMemoryStorage({}, { throwOnSet: true }));
  store.setItem(look.SHARED_LOOK_KEY, '7');
  assert.deepEqual(look.sharedLook(), {});
  assert.equal(look.lookSynced(), false);
});

test('the pre-paint script paints the tab\'s own look, or the shared one while synced', () => {
  const src = readFileSync(new URL('../../../js/prePaintTheme.js', import.meta.url), 'utf8');
  const painted = (local, tab) => {
    const attrs = new Map();
    vm.runInNewContext(src, {
      document: { documentElement: { setAttribute: (k, v) => attrs.set(k, v) } },
      localStorage: createMemoryStorage(local), sessionStorage: createMemoryStorage(tab),
      window: { matchMedia: () => ({ matches: false }) },
    });
    return [attrs.get('data-theme'), attrs.get('data-accent'), attrs.get('data-motion')];
  };
  const local = { drawingApp_theme: 'dark', drawingApp_accent: 'pink', drawingApp_motion: '{"mode":"fire"}' };
  const own = { drawingApp_tabLook: JSON.stringify({ drawingApp_theme: 'light', drawingApp_accent: 'blue', drawingApp_motion: '{"mode":"neon"}' }) };
  assert.deepEqual(painted(local, own), ['light', 'blue', 'neon']);
  assert.deepEqual(painted({ ...local, drawingApp_syncLook: '1' }, own), ['dark', 'pink', 'fire']);
  assert.deepEqual(painted(local, {}), ['dark', 'pink', 'fire'], 'a new tab');
});
