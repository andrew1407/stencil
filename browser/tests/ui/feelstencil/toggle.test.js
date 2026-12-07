// The feelstencil toggle (js/ui/feelstencil/toggle.js over skin/session.js and adopt.js): on, the page is stamped, and
// Grass, Transition motion and drawing and the light face become the user's own; off gives back what they replaced.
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

const { toggleFeelStencil, feelStencilActive, TILE_VAR, ON_TILE_VAR } = await import('../../../js/ui/feelstencil/toggle.js');
const { playStencilActive } = await import('../../../js/ui/playstencil/toggle.js');
const { SKY_CLASS } = await import('../../../js/ui/feelstencil/sky.js');
const { motionPrefs, setMotionPrefs, reloadMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');
const { activateShow, heldShow } = await import('../../../js/ui/logo/stageTrigger.js');
const { matchTypedWord } = await import('../../../js/ui/bindings/keys/typedWords.js');
const { publish: emit, EVENTS } = await import('../../../js/eventBus/appBus.js');
const { SKIN_STORAGE_KEY } = await import('../../../js/ui/skin/stored.js');
const { OFF_TOAST } = await import('../../../js/ui/feelstencil/rules.js');

const makeApp = (over = {}) => {
  const app = {
    image: { width: 1024, height: 768 }, accent: 'crimson', customAccent: null, calls: [],
    get theme() { return doc.documentElement.getAttribute('data-theme'); },
    accents: {
      themeMode: 'dark',
      setThemeMode(mode) { app.calls.push(['theme', mode]); this.themeMode = mode; doc.documentElement.setAttribute('data-theme', mode); },
      setAccent: (key) => { app.calls.push(['accent', key]); app.accent = key; app.customAccent = null; emit(EVENTS.accentChanged, key); },
      setCustomAccent: (hex) => { app.calls.push(['custom', hex]); app.customAccent = hex; emit(EVENTS.accentChanged, hex); },
    },
    ...over,
  };
  return app;
};
const tile = () => doc.documentElement.style.getPropertyValue(TILE_VAR);

test('on: stamped, Grass, Transition both ways and light; off gives every one back', async () => {
  reloadMotionPrefs();
  const app = makeApp();
  assert.equal(await toggleFeelStencil(app), true);
  assert.equal(feelStencilActive(), true);
  assert.equal(doc.documentElement.getAttribute('data-skin'), 'feelstencil');
  assert.deepEqual(app.calls, [['accent', 'grass'], ['theme', 'light']]);
  assert.equal(motionPrefs().mode, 'transition');
  assert.equal(motionPrefs().drawing, 'transition');
  assert.equal(store.get(SKIN_STORAGE_KEY), 'feelstencil');
  assert.equal(tile(), '#16a34a', 'the word lays the tiles in Grass');
  emit(EVENTS.accentChanged, '#047857');
  assert.equal(tile(), '#047857', 'Green lays them in its own');
  assert.equal(await toggleFeelStencil(app), false);
  assert.equal(doc.documentElement.hasAttribute('data-skin'), false);
  assert.equal(tile(), '', 'the tile colour goes with the skin');
  assert.deepEqual(app.calls.slice(2), [['accent', 'crimson'], ['theme', 'dark']]);
  assert.equal(motionPrefs().mode, 'particles');
  assert.equal(store.has(SKIN_STORAGE_KEY), false);
});

test('the tile ink follows the pick: dark on white, white on black and on Grass, gone with the skin', async () => {
  const app = makeApp();
  const ink = () => doc.documentElement.style.getPropertyValue(ON_TILE_VAR);
  await toggleFeelStencil(app);
  assert.equal(ink(), '#ffffff');
  emit(EVENTS.accentChanged, '#ffffff');
  assert.equal(ink(), '#1a1a1a', 'a white tile takes dark type and pictograms');
  emit(EVENTS.accentChanged, '#000000');
  assert.equal(ink(), '#ffffff');
  await toggleFeelStencil(app);
  assert.equal(ink(), '');
});

test('the light layer goes in first under <body> and comes out with the skin', async () => {
  const kids = [];
  doc.body.insertBefore = (el) => { kids.unshift(el); el.remove = () => kids.splice(kids.indexOf(el), 1); };
  const app = makeApp();
  await toggleFeelStencil(app);
  assert.equal(kids.length, 1);
  assert.equal(kids[0].className, SKY_CLASS);
  await toggleFeelStencil(app);
  assert.equal(kids.length, 0);
});

test('the word toasts each way and takes the page from another skin; the hold turns it off', async () => {
  reloadMotionPrefs();
  const app = makeApp();
  assert.equal(await activateShow('playStencil', app), true);
  assert.equal(await activateShow('feelStencil', app), true);
  assert.equal(playStencilActive(), false, 'one skin at a time');
  assert.equal(feelStencilActive(), true);
  assert.equal(toasts.at(-1), 'Secret activated');
  assert.equal(heldShow(app), 'feelStencil', 'Grass, Transition both ways and light: the hold turns it off');
  setMotionPrefs({ drawing: 'neon' });
  assert.equal(heldShow(app), 'makeItSmall', 'another line drawing opens the plain green show');
  setMotionPrefs({ drawing: 'transition' });
  assert.equal(await activateShow('feelStencil', app), false);
  assert.equal(toasts.at(-1), OFF_TOAST);
  assert.equal(matchTypedWord('xxfeelstencil'), 'feelStencil');
});

test('on, the mark is the orb in the tile colour; off puts the app\'s own back', async () => {
  const logo = createStubElement('svg');
  logo.innerHTML = '<rect/>';
  doc.body.querySelector = (sel) => (sel === 'svg.app-logo' ? logo : null);
  doc.body.querySelectorAll = () => [];
  const app = makeApp({ accent: 'grass' });
  await toggleFeelStencil(app);
  assert.match(logo.innerHTML, /stroke="#16a34a"/);
  emit(EVENTS.accentChanged, '#ff8800');
  assert.match(logo.innerHTML, /stroke="#ff8800"/);
  await toggleFeelStencil(app);
  assert.equal(logo.innerHTML, '<rect/>');
});
