// The playstencil toggle (js/ui/playstencil/toggle.js over skin/session.js and adopt.js): on, the page is stamped, and
// Blue, Transition motion and drawing and the light face become the user's own; off gives back what they replaced.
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

const { togglePlayStencil, playStencilActive, GROUND_VAR, PALE_ATTR } = await import('../../../js/ui/playstencil/toggle.js');
const { creedActive } = await import('../../../js/ui/creed/toggle.js');
const { motionPrefs, setMotionPrefs, reloadMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');
const { activateShow, heldShow } = await import('../../../js/ui/logo/stageTrigger.js');
const { matchTypedWord } = await import('../../../js/ui/bindings/keys/typedWords.js');
const { publish: emit, EVENTS } = await import('../../../js/eventBus/appBus.js');
const { SKIN_STORAGE_KEY } = await import('../../../js/ui/skin/stored.js');
const { OFF_TOAST, PLAYSTENCIL } = await import('../../../js/ui/playstencil/rules.js');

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
const ground = () => doc.documentElement.style.getPropertyValue(GROUND_VAR);

test('on: stamped, Blue, Transition both ways and light; off gives every one back', async () => {
  reloadMotionPrefs();
  const app = makeApp();
  assert.equal(await togglePlayStencil(app), true);
  assert.equal(playStencilActive(), true);
  assert.equal(doc.documentElement.getAttribute('data-skin'), 'playstencil');
  assert.deepEqual(app.calls, [['accent', 'blue'], ['theme', 'light']]);
  assert.equal(motionPrefs().mode, 'transition');
  assert.equal(motionPrefs().drawing, 'transition');
  assert.equal(store.get(SKIN_STORAGE_KEY), 'playstencil');
  assert.equal(ground(), '#2563eb', 'the word grounds the page in Blue');
  assert.equal(doc.documentElement.hasAttribute(PALE_ATTR), false);
  emit(EVENTS.accentChanged, '#ffffff');
  assert.equal(ground(), '#ffffff', 'White grounds it white');
  assert.equal(doc.documentElement.hasAttribute(PALE_ATTR), true, '…a pale ground');
  emit(EVENTS.accentChanged, '#be123c');
  assert.equal(ground(), '#be123c', 'any other pick grounds it in its own colour');
  assert.equal(doc.documentElement.hasAttribute(PALE_ATTR), false);
  emit(EVENTS.accentChanged, '#f7f9fd');
  assert.equal(doc.documentElement.hasAttribute(PALE_ATTR), true, 'a near-white is pale too');
  assert.equal(await togglePlayStencil(app), false);
  assert.equal(doc.documentElement.hasAttribute('data-skin'), false);
  assert.equal(ground(), '', 'the ground goes with the skin');
  assert.equal(doc.documentElement.hasAttribute(PALE_ATTR), false);
  assert.deepEqual(app.calls.slice(2), [['accent', 'crimson'], ['theme', 'dark']]);
  assert.equal(motionPrefs().mode, 'particles');
  assert.equal(store.has(SKIN_STORAGE_KEY), false);
});

test('a custom colour the user had comes back; one they picked meanwhile stands', async () => {
  reloadMotionPrefs();
  const app = makeApp({ customAccent: '#ff8800' });
  await togglePlayStencil(app);
  await togglePlayStencil(app);
  assert.deepEqual(app.calls.filter(([k]) => k !== 'theme'), [['accent', 'blue'], ['custom', '#ff8800']]);
  const own = makeApp();
  await togglePlayStencil(own);
  own.accents.setCustomAccent('#00aa00');
  const before = own.calls.length;
  await togglePlayStencil(own);
  assert.deepEqual(own.calls.slice(before).filter(([k]) => k !== 'theme'), [], 'their own pick is kept');
});

test('the word toasts each way and takes the page from another skin; the hold turns it off', async () => {
  reloadMotionPrefs();
  const app = makeApp();
  assert.equal(await activateShow('stencilCreed', app), true);
  assert.equal(await activateShow('playStencil', app), true);
  assert.equal(creedActive(), false, 'one skin at a time');
  assert.equal(playStencilActive(), true);
  assert.equal(toasts.at(-1), 'Secret activated');
  assert.equal(heldShow(app), 'playStencil', 'Blue, Transition both ways and light: the hold turns it off');
  setMotionPrefs({ drawing: 'neon' });
  assert.equal(heldShow(app), null, 'another line drawing opens nothing on Blue');
  setMotionPrefs({ drawing: 'transition' });
  assert.equal(await activateShow('playStencil', app), false);
  assert.equal(toasts.at(-1), OFF_TOAST);
  assert.equal(matchTypedWord('xxplaystencil'), 'playStencil');
});

test('on, the mark is the wave tile in the ground; off puts the app\'s own back', async () => {
  const logo = createStubElement('svg');
  logo.innerHTML = '<rect/>';
  doc.body.querySelector = (sel) => (sel === 'svg.app-logo' ? logo : null);
  doc.body.querySelectorAll = () => [];
  const app = makeApp({ accent: 'blue' });
  await togglePlayStencil(app);
  assert.match(logo.innerHTML, /fill="#2563eb"/);
  emit(EVENTS.accentChanged, '#ff8800');
  assert.match(logo.innerHTML, /fill="#ff8800"/);
  await togglePlayStencil(app);
  assert.equal(logo.innerHTML, '<rect/>');
});
