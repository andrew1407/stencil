// The vice toggle (js/ui/vice/toggle.js over skin/session.js and adopt.js): on, the page is stamped and Pink, Neon
// motion, Neon drawing and the dark face become the user's own; off gives back what they replaced.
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

const { toggleVice, viceActive } = await import('../../../js/ui/vice/toggle.js');
const { retrowaveActive } = await import('../../../js/ui/retrowave/toggle.js');
const { motionPrefs, setMotionPrefs, reloadMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');
const { activateShow, heldShow } = await import('../../../js/ui/logo/stageTrigger.js');
const { matchTypedWord } = await import('../../../js/ui/bindings/keys/typedWords.js');
const { publish: emit, EVENTS } = await import('../../../js/eventBus/appBus.js');
const { SKIN_STORAGE_KEY } = await import('../../../js/ui/skin/stored.js');
const { OFF_TOAST } = await import('../../../js/ui/vice/rules.js');
const { themeSwap } = await import('../../../js/ui/motion/surface/themeSwapPlay.js');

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

test('on: stamped, Pink, Neon and dark stored as the user\'s; off gives every one back', async () => {
  reloadMotionPrefs();
  const app = makeApp();
  assert.equal(await toggleVice(app), true);
  assert.equal(viceActive(), true);
  assert.equal(doc.documentElement.getAttribute('data-skin'), 'vice');
  assert.deepEqual(app.calls, [['accent', 'pink'], ['theme', 'dark']]);
  assert.equal(motionPrefs().mode, 'neon');
  assert.equal(motionPrefs().drawing, 'neon');
  assert.equal(store.get(SKIN_STORAGE_KEY), 'vice');
  assert.equal(await toggleVice(app), false);
  assert.equal(doc.documentElement.hasAttribute('data-skin'), false);
  assert.deepEqual(app.calls.slice(2), [['accent', 'blue'], ['theme', 'light']]);
  assert.equal(motionPrefs().mode, 'particles');
  assert.equal(store.has(SKIN_STORAGE_KEY), false);
});

test('the word toasts each way and takes the page from another skin; the hold needs all four', async () => {
  reloadMotionPrefs();
  const app = makeApp();
  assert.equal(await activateShow('retrowave', app), true);
  assert.equal(await activateShow('beWiseNovice', app), true);
  assert.equal(retrowaveActive(), false, 'one skin at a time');
  assert.equal(viceActive(), true);
  assert.equal(toasts.at(-1), 'Secret activated');
  assert.equal(heldShow(app), 'beWiseNovice', 'pink, Neon, Neon-drawn and dark: the hold turns it off');
  setMotionPrefs({ drawing: 'particles' });
  assert.equal(heldShow(app), 'pinkVibe', 'another line drawing is the pink show');
  setMotionPrefs({ drawing: 'neon' });
  assert.equal(await activateShow('beWiseNovice', app), false);
  assert.equal(toasts.at(-1), OFF_TOAST);
  assert.equal(matchTypedWord('xxbewisenovice'), 'beWiseNovice');
});

test('on, the mark is a pink script S and every glyph a blip; an accent pick re-tints the mark; off puts the app\'s own back', async () => {
  const { icon } = await import('../../../js/ui/icons.js');
  const logo = createStubElement('svg');
  logo.innerHTML = '<rect/>';
  doc.body.querySelector = (sel) => (sel === 'svg.app-logo' ? logo : null);
  doc.body.querySelectorAll = () => [];
  const app = makeApp({ accent: 'pink' });
  await toggleVice(app);
  assert.match(logo.innerHTML, /stroke="#ec4899"/, 'the S in the accent');
  assert.match(logo.innerHTML, /fill="#5d5867"/, 'over the speckled card');
  assert.match(icon('pencil'), /vc-card/, 'a glyph assembled now is weapon-card art');
  emit(EVENTS.accentChanged, '#ff8800');
  assert.match(logo.innerHTML, /#ff8800/);
  await toggleVice(app);
  assert.equal(logo.innerHTML, '<rect/>');
  assert.doesNotMatch(icon('pencil'), /vc-card/);
});

test('a switch from another skin is one flood: the user\'s own face never paints between the two', async () => {
  reloadMotionPrefs();
  const app = makeApp();
  assert.equal(await activateShow('retrowave', app), true);
  // As the real controller does, each accent and face write floods unless a flood is already writing.
  const { setAccent, setThemeMode } = app.accents;
  app.accents.setAccent = (key) => themeSwap(() => setAccent(key));
  app.accents.setThemeMode = function (mode) { themeSwap(() => setThemeMode.call(this, mode)); };
  const seen = [];
  doc.startViewTransition = (update) => {
    update();
    seen.push(doc.documentElement.getAttribute('data-skin'));
    return { ready: Promise.resolve(), finished: Promise.resolve() };
  };
  try {
    assert.equal(await activateShow('beWiseNovice', app), true);
  } finally { delete doc.startViewTransition; }
  assert.deepEqual(seen, ['vice']);
  assert.equal(app.accent, 'pink');
  assert.equal(await activateShow('beWiseNovice', app), false);
});
