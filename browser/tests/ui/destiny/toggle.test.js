// The destiny toggle (js/ui/destiny/toggle.js over skin/session.js and adopt.js): on, the page is stamped and Crimson,
// Fire motion, Particles drawing and the dark face become the user's own; off gives back what they replaced.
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
  doc.documentElement.setAttribute('data-theme', 'light');
  globalThis.matchMedia = () => ({ matches: false });
  globalThis.requestAnimationFrame = (fn) => setTimeout(fn, 0);
});

const { toggleDestiny, destinyActive } = await import('../../../js/ui/destiny/toggle.js');
const { viceActive } = await import('../../../js/ui/vice/toggle.js');
const { motionPrefs, setMotionPrefs, reloadMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');
const { activateShow, heldShow } = await import('../../../js/ui/logo/stageTrigger.js');
const { matchTypedWord } = await import('../../../js/ui/bindings/keys/typedWords.js');
const { publish: emit, EVENTS } = await import('../../../js/eventBus/appBus.js');
const { SKIN_STORAGE_KEY } = await import('../../../js/ui/skin/stored.js');
const { OFF_TOAST } = await import('../../../js/ui/destiny/rules.js');

const makeApp = (over = {}) => {
  const app = {
    image: { width: 1024, height: 768 }, accent: 'blue', customAccent: null, calls: [],
    get theme() { return doc.documentElement.getAttribute('data-theme'); },
    accents: {
      themeMode: 'light',
      setThemeMode(mode) { app.calls.push(['theme', mode]); this.themeMode = mode; doc.documentElement.setAttribute('data-theme', mode); },
      setAccent: (key) => { app.calls.push(['accent', key]); app.accent = key; app.customAccent = null; emit(EVENTS.accentChanged, key); },
      setCustomAccent: (hex) => { app.calls.push(['custom', hex]); app.customAccent = hex; },
    },
    ...over,
  };
  return app;
};

test('on: stamped, Crimson, Fire, Particles and dark stored as the user\'s; off gives every one back', async () => {
  reloadMotionPrefs();
  const app = makeApp();
  assert.equal(await toggleDestiny(app), true);
  assert.equal(destinyActive(), true);
  assert.equal(doc.documentElement.getAttribute('data-skin'), 'destiny');
  assert.deepEqual(app.calls, [['accent', 'crimson'], ['theme', 'dark']]);
  assert.equal(motionPrefs().mode, 'fire');
  assert.equal(motionPrefs().drawing, 'particles');
  assert.equal(store.get(SKIN_STORAGE_KEY), 'destiny');
  assert.equal(await toggleDestiny(app), false);
  assert.equal(doc.documentElement.hasAttribute('data-skin'), false);
  assert.deepEqual(app.calls.slice(2), [['accent', 'blue'], ['theme', 'light']]);
  assert.equal(motionPrefs().mode, 'particles');
  assert.equal(store.has(SKIN_STORAGE_KEY), false);
});

test('the word toasts each way and takes the page from another skin; the hold needs all four', async () => {
  reloadMotionPrefs();
  const app = makeApp();
  assert.equal(await activateShow('beWiseNovice', app), true);
  assert.equal(await activateShow('lookOfDestiny', app), true);
  assert.equal(viceActive(), false, 'one skin at a time');
  assert.equal(destinyActive(), true);
  assert.equal(toasts.at(-1), 'Secret activated');
  assert.equal(heldShow(app), 'lookOfDestiny', 'crimson, Fire, Particles-drawn and dark: the hold turns it off');
  setMotionPrefs({ drawing: 'neon' });
  assert.equal(heldShow(app), 'firework', 'another line drawing is the firework');
  setMotionPrefs({ drawing: 'particles' });
  assert.equal(await activateShow('lookOfDestiny', app), false);
  assert.equal(toasts.at(-1), OFF_TOAST);
  assert.equal(matchTypedWord('xxlookofdestiny'), 'lookOfDestiny');
});

test('on, the mark is the orb in its diamond and every glyph an emblem; an accent pick re-tints the orb; off puts the app\'s own back', async () => {
  const { icon } = await import('../../../js/ui/icons.js');
  const logo = createStubElement('svg');
  logo.innerHTML = '<rect/>';
  doc.body.querySelector = (sel) => (sel === 'svg.app-logo' ? logo : null);
  doc.body.querySelectorAll = () => [];
  const app = makeApp({ accent: 'crimson' });
  await toggleDestiny(app);
  assert.match(logo.innerHTML, /stop-color="#be123c"/, 'the orb in the accent');
  assert.match(logo.innerHTML, /stroke="#8d918a"/, 'in the silver diamond');
  assert.match(icon('pencil'), /ds-rune/, 'a glyph assembled now is an emblem');
  emit(EVENTS.accentChanged, '#ff8800');
  assert.match(logo.innerHTML, /#ff8800/);
  await toggleDestiny(app);
  assert.equal(logo.innerHTML, '<rect/>');
  assert.doesNotMatch(icon('pencil'), /ds-rune/);
});
