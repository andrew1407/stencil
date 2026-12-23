// A tab beside another (js/ui/bindings/lookFollow.js): unsynced it hears nothing of the other's look, synced it wears all
// of it and tells no one back. The other tab is played by writing localStorage and firing its storage event.
import test, { beforeEach } from 'node:test';
import assert from 'node:assert/strict';
import { installSkinPage } from '../../helpers/skinToggleRig.js';
import { createMemoryStorage } from '../../helpers/memoryStorage.js';

const { doc, store } = installSkinPage();
Object.defineProperty(globalThis, 'sessionStorage', { value: createMemoryStorage(), configurable: true, writable: true });
const { followLook, setLookSync } = await import('../../../js/ui/bindings/lookFollow.js');
const look = await import('../../../js/core/settings/tabLook.js');
const { AccentController } = await import('../../../js/ui/accent/controller.js');
const { SettingsController } = await import('../../../js/core/settings/controller.js');
const { motionPrefs, reloadMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');
const { fsEdgeReveal, onFsEdgeReveal } = await import('../../../js/core/settings/fsReveal.js');
const { onToolbarLayout } = await import('../../../js/core/settings/toolbarLayout.js');

const FIELDS = { color: '#ffff00', pointColor: '', thickness: 2, pointSize: 4, style: 'solid', defaultFillColor: '#ffffff',
  selGlowColor: '#ffc800', hoverRingColor: '#7c3aed', focusRingColor: '#7c3aed', holdDrawDelay: 400 };
let app, hear;
const settle = () => new Promise((r) => { setTimeout(r, 40); });
const makeTab = () => {
  const root = doc.documentElement;
  const heard = {};
  globalThis.window = { addEventListener: (t, fn) => { heard[t] = fn; }, dispatchEvent: () => true, innerWidth: 800, innerHeight: 600 };
  root.style.getPropertyValue ??= () => '';
  const a = {
    ...FIELDS, saves: 0, told: [],
    get accent() { return root.getAttribute('data-accent') || 'violet'; },
    get customAccent() { return root.style.getPropertyValue('--accent') || null; },
    get theme() { return root.getAttribute('data-theme'); },
    renderer: { redraw() {} }, storage: { saveSoon: () => { a.saves++; } }, remoteSync: { scheduleRemoteSync() {} },
    tabs: { broadcastAccent: (k) => a.told.push(k) },
    input: { setHoldDrawDelay: (v) => { a.holdDrawDelay = v; } },
  };
  a.accents = new AccentController(a);
  a.settings = new SettingsController(a);
  followLook(a);
  return [a, (key, value) => { if (value === null) store.delete(key); else if (value !== undefined) store.set(key, value); heard.storage({ key }); }];
};
beforeEach(() => {
  store.clear(); sessionStorage.clear(); reloadMotionPrefs();
  doc.documentElement.setAttribute('data-theme', 'light');
  doc.documentElement.setAttribute('data-accent', 'violet');
  doc.documentElement.style.removeProperty('--accent');
  [app, hear] = makeTab();
});
const OTHER = { drawingApp_theme: 'dark', drawingApp_accent: 'pink', drawingApp_motion: '{"mode":"none","drawing":"neon","speed":0.9,"consoleSpeed":0.2,"multiWindow":true,"hoverPreview":false}',
  drawingApp_fsEdgeReveal: 'off', drawingApp_toolbarLayout: '{"sections":[]}' };
const DRAWN = { color: '#010203', pointColor: '#040506', thickness: 9, pointSize: 11, style: 'dashed', defaultFillColor: '#070809',
  selGlowColor: '#0a0b0c', hoverRingColor: '#0d0e0f', focusRingColor: '#101112', holdDrawDelay: 900 };
const worn = () => ({ theme: app.theme, accent: app.accent, custom: app.customAccent, ...motionPrefs(), fs: fsEdgeReveal(),
  ...Object.fromEntries(Object.keys(FIELDS).map((f) => [f, app[f]])) });

test('unsynced, nothing another tab stores moves this one', async () => {
  const before = worn();
  for (const [k, v] of Object.entries(OTHER)) hear(k, v);
  hear(look.SHARED_LOOK_KEY, JSON.stringify({ customAccent: '#123456', ...DRAWN }));
  await settle();
  assert.deepEqual(worn(), before);
  assert.equal(app.saves, 0);
});

test('unsynced, this tab\'s own picks are told to no one', async () => {
  app.accents.setAccent('pink');
  app.accents.setCustomAccent('#123456', null, { flood: false });
  app.settings.setColor('#abcdef');
  app.settings.setVisualColor('fill', '#abcdef');
  await settle();
  assert.deepEqual(app.told, []);
  assert.equal(store.has(look.SHARED_LOOK_KEY), false);
});

test('the switch turned on in another tab: its whole look is worn at once, and nothing is saved or told back', async () => {
  const moved = [];
  const offs = [onFsEdgeReveal((on) => moved.push(['fs', on])), onToolbarLayout(() => moved.push(['toolbar']))];
  for (const [k, v] of Object.entries(OTHER)) store.set(k, v);
  store.set(look.SHARED_LOOK_KEY, JSON.stringify({ customAccent: null, ...DRAWN }));
  hear(look.LOOK_SYNC_KEY, '1');
  await settle();
  offs.forEach((off) => off());
  assert.deepEqual(worn(), { theme: 'dark', accent: 'pink', custom: null, mode: 'none', drawing: 'neon', speed: 0.9, consoleSpeed: 0.2,
    multiWindow: true, hoverPreview: false, fs: false, ...DRAWN });
  assert.deepEqual(moved, [['fs', false], ['toolbar']]);
  assert.deepEqual([app.saves, app.told], [0, []], 'the project here is left to its next edit');
});

test('synced, each change is followed as it comes; switched off, each tab keeps what it wears', async () => {
  setLookSync(app, true);
  assert.equal(JSON.parse(store.get(look.SHARED_LOOK_KEY)).color, FIELDS.color, 'this tab\'s drawing defaults are the shared ones');
  hear('drawingApp_theme', 'dark');
  hear(look.SHARED_LOOK_KEY, JSON.stringify({ thickness: 7, customAccent: '#123456' }));
  await settle();
  assert.deepEqual([app.theme, app.thickness, app.customAccent], ['dark', 7, '#123456']);
  hear(look.LOOK_SYNC_KEY, null);
  hear('drawingApp_theme', 'light');
  await settle();
  assert.deepEqual([app.theme, app.accents.themeMode], ['dark', 'dark']);
});

test('synced, this tab\'s picks are told: the preset by the worker, a custom accent and the drawing defaults shared', async () => {
  setLookSync(app, true);
  app.accents.setCustomAccent('#123456', null, { flood: false });
  assert.equal(look.sharedLook().customAccent, '#123456');
  app.accents.setAccent('blue');
  assert.deepEqual([app.told, look.sharedLook().customAccent], [['blue'], null]);
  app.settings.setColor('#abcdef');
  app.settings.setThickness(12);
  app.settings.setVisualColor('selGlow', '#fedcba');
  app.settings.setColor('#000001', { persist: false });
  const { color, pointColor, thickness, selGlowColor } = look.sharedLook();
  assert.deepEqual([color, pointColor, thickness, selGlowColor], ['#abcdef', FIELDS.color, 12, '#fedcba'], 'a live drag waits for its commit');
  await settle();
});

test('a project\'s own settings stay its own while synced', () => {
  setLookSync(app, true);
  const before = store.get(look.SHARED_LOOK_KEY);
  Object.assign(app, { imageFilter: 'none', filterColor: '#000000' });
  app.settings.setShowLines(false);
  app.settings.setImageFilter('bw');
  assert.equal(store.get(look.SHARED_LOOK_KEY), before);
});
