// Following another tab of this browser (ui/bindings/theme.js): its stored skin is worn here through
// followStoredSkin (ui/logo/stageTrigger.js) and its stored motion through adoptStoredMotionPrefs
// (ui/motion/motionPrefs.js), and this tab writes none of it back, its own skin's give-back included,
// so the tab that acted is the one whose look stands (two tabs mid-switch never undo each other).
import { test, beforeEach } from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';

let store, writes, toasts;
beforeEach(() => {
  globalThis.window ??= new EventTarget();
  store = new Map();
  writes = [];
  globalThis.localStorage = {
    getItem: (k) => store.get(k) ?? null,
    setItem: (k, v) => { writes.push(k); store.set(k, String(v)); },
    removeItem: (k) => { writes.push(k); store.delete(k); },
  };
  toasts = [];
  const balloon = createStubElement('stencil-notifications', { notify: (msg) => toasts.push(msg) });
  const link = createStubElement('link');
  const doc = installDom({
    body: createStubElement('body'),
    getElementById: (id) => (id === 'notify-balloon' ? balloon : null),
    querySelector: (sel) => (sel === 'link[rel="icon"]' ? link : null),
  });
  doc.documentElement.setAttribute('data-theme', 'light');
  globalThis.matchMedia = () => ({ matches: false });
});

const { toggleAqua, aquaActive } = await import('../../../js/ui/aqua/toggle.js');
const { webcoreActive } = await import('../../../js/ui/webcore/toggle.js');
const { followStoredSkin } = await import('../../../js/ui/logo/stageTrigger.js');
const { motionPrefs, reloadMotionPrefs, setMotionOverride, adoptStoredMotionPrefs, MOTION_STORAGE_KEY } =
  await import('../../../js/ui/motion/motionPrefs.js');
const { SKIN_STORAGE_KEY } = await import('../../../js/ui/skin/stored.js');

const makeApp = () => {
  const app = {
    image: { width: 1024, height: 768 }, accent: 'violet', customAccent: null, storage: { incognito: false }, calls: [],
    accents: {
      setAccent: (key) => { app.calls.push(['accent', key]); app.accent = key; },
      setCustomAccent: (hex) => { app.calls.push(['custom', hex]); app.customAccent = hex; },
    },
  };
  return app;
};
// What another tab's own switch leaves in this browser's storage.
const otherTabStores = (skin, motion) => {
  if (skin) store.set(SKIN_STORAGE_KEY, skin); else store.delete(SKIN_STORAGE_KEY);
  if (motion) store.set(MOTION_STORAGE_KEY, JSON.stringify({ ...motionPrefs(), ...motion }));
};

test('a skin another tab put on is worn here quietly: no look adopted, no toast, nothing stored', async () => {
  reloadMotionPrefs();
  const app = makeApp();
  otherTabStores('aqua');
  writes.length = 0;
  await followStoredSkin(app);
  assert.equal(aquaActive(), true);
  assert.deepEqual(app.calls, [], 'the accent is the other tab\'s to set');
  assert.equal(motionPrefs().mode, 'particles', 'and so is the motion');
  otherTabStores(null);
  await followStoredSkin(app);
  assert.equal(aquaActive(), false, 'off again when the other tab took it off');
  assert.deepEqual([writes, toasts], [[], []]);
});

test('another tab switching skins wins: this tab gives back nothing of the skin it had put on', async () => {
  reloadMotionPrefs();
  const app = makeApp();
  await toggleAqua(app);
  assert.deepEqual(app.calls.splice(0), [['accent', 'blue']], 'this tab put aqua on, Blue and Sliding with it');
  otherTabStores('webcore', { mode: 'none', drawing: false });
  writes.length = 0;
  adoptStoredMotionPrefs();
  await followStoredSkin(app);
  assert.deepEqual([aquaActive(), webcoreActive()], [false, true], 'the other tab\'s skin is worn');
  assert.deepEqual(app.calls, [], 'no stale accent given back over the other tab\'s');
  assert.equal(motionPrefs().mode, 'none', 'nor a stale motion');
  assert.deepEqual(writes, [], 'and nothing written back for the other tabs to follow');
  assert.equal(JSON.parse(store.get(MOTION_STORAGE_KEY)).mode, 'none');
});

test('motion another tab stored is worn as stored, lifting a session override, and never written back', () => {
  reloadMotionPrefs();
  setMotionOverride({ mode: 'transition' });
  otherTabStores(null, { mode: 'water' });
  writes.length = 0;
  assert.equal(adoptStoredMotionPrefs().mode, 'water');
  assert.equal(motionPrefs().mode, 'water', 'the override is gone with it');
  assert.equal(document.documentElement.getAttribute('data-motion'), 'water', 'restamped on the page');
  assert.deepEqual(writes, []);
});
