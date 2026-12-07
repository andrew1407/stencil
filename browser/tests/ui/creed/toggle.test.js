// The creed toggle (js/ui/creed/toggle.js over skin/session.js and adopt.js): on, the page is stamped and Aqua,
// Water motion, Particles drawing and the light face become the user's own; off gives back what they replaced.
import { test, beforeEach } from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';
import { installMemoryStorage } from '../../helpers/memoryStorage.js';

let doc, store, toasts;
beforeEach(() => {
  globalThis.window ??= new EventTarget();
  store = installMemoryStorage()._map;
  toasts = [];
  const balloon = createStubElement('stencil-notifications', { notify: (msg) => toasts.push(msg) });
  const link = createStubElement('link');
  doc = installDom({
    body: createStubElement('body'),
    getElementById: (id) => (id === 'notify-balloon' ? balloon : null),
    querySelector: (sel) => (sel === 'link[rel="icon"]' ? link : null),
  });
  doc.documentElement.setAttribute('data-theme', 'dark');
  globalThis.matchMedia = () => ({ matches: false });
  globalThis.requestAnimationFrame = (fn) => setTimeout(fn, 0);
});

const { toggleCreed, creedActive } = await import('../../../js/ui/creed/toggle.js');
const { destinyActive } = await import('../../../js/ui/destiny/toggle.js');
const { motionPrefs, setMotionPrefs, reloadMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');
const { activateShow, heldShow } = await import('../../../js/ui/logo/stageTrigger.js');
const { matchTypedWord } = await import('../../../js/ui/bindings/keys/typedWords.js');
const { publish: emit, EVENTS } = await import('../../../js/eventBus/appBus.js');
const { SKIN_STORAGE_KEY } = await import('../../../js/ui/skin/stored.js');
const { OFF_TOAST } = await import('../../../js/ui/creed/rules.js');

const makeApp = (over = {}) => {
  const app = {
    image: { width: 1024, height: 768 }, accent: 'crimson', customAccent: null, calls: [],
    get theme() { return doc.documentElement.getAttribute('data-theme'); },
    accents: {
      themeMode: 'dark',
      setThemeMode(mode) { app.calls.push(['theme', mode]); this.themeMode = mode; doc.documentElement.setAttribute('data-theme', mode); },
      setAccent: (key) => { app.calls.push(['accent', key]); app.accent = key; app.customAccent = null; emit(EVENTS.accentChanged, key); },
      setCustomAccent: (hex) => { app.calls.push(['custom', hex]); app.customAccent = hex; },
    },
    ...over,
  };
  return app;
};

test('on: stamped, Aqua, Water, Particles and light stored as the user\'s, off gives every one back', async () => {
  reloadMotionPrefs();
  const app = makeApp();
  assert.equal(await toggleCreed(app), true);
  assert.equal(creedActive(), true);
  assert.equal(doc.documentElement.getAttribute('data-skin'), 'creed');
  assert.deepEqual(app.calls, [['accent', 'aqua'], ['theme', 'light']]);
  assert.equal(motionPrefs().mode, 'water');
  assert.equal(motionPrefs().drawing, 'particles');
  assert.equal(store.get(SKIN_STORAGE_KEY), 'creed');
  assert.equal(await toggleCreed(app), false);
  assert.equal(doc.documentElement.hasAttribute('data-skin'), false);
  assert.deepEqual(app.calls.slice(2), [['accent', 'crimson'], ['theme', 'dark']]);
  assert.equal(motionPrefs().mode, 'particles');
  assert.equal(store.has(SKIN_STORAGE_KEY), false);
});

test('the word toasts each way and takes the page from another skin; the hold needs all four', async () => {
  reloadMotionPrefs();
  const app = makeApp();
  assert.equal(await activateShow('lookOfDestiny', app), true);
  assert.equal(await activateShow('stencilCreed', app), true);
  assert.equal(destinyActive(), false, 'one skin at a time');
  assert.equal(creedActive(), true);
  assert.equal(toasts.at(-1), 'Secret activated');
  assert.equal(heldShow(app), 'stencilCreed', 'blue, Water, Particles-drawn and light: the hold turns it off');
  setMotionPrefs({ drawing: 'neon' });
  assert.equal(heldShow(app), 'waterShow', 'another line drawing is the water show');
  setMotionPrefs({ drawing: 'particles' });
  assert.equal(await activateShow('stencilCreed', app), false);
  assert.equal(toasts.at(-1), OFF_TOAST);
  assert.equal(matchTypedWord('xxstencilcreed'), 'stencilCreed');
});

test('on, the mark is the crest; an accent pick re-tints its glow; off puts the app\'s own back', async () => {
  const logo = createStubElement('svg');
  logo.innerHTML = '<rect/>';
  doc.body.querySelector = (sel) => (sel === 'svg.app-logo' ? logo : null);
  doc.body.querySelectorAll = () => [];
  const app = makeApp({ accent: 'blue' });
  await toggleCreed(app);
  assert.match(logo.innerHTML, /fill="#0891b2"/, 'the glow in the accent the word sets, aqua');
  assert.equal((logo.innerHTML.match(/<path d="M[^"]+Z"\/>/g) || []).length, 6, 'the S and two blades, glow and body');
  emit(EVENTS.accentChanged, '#ff8800');
  assert.match(logo.innerHTML, /#ff8800/);
  await toggleCreed(app);
  assert.equal(logo.innerHTML, '<rect/>');
});
