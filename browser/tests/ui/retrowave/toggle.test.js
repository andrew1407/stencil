// The retrowave toggle (js/ui/retrowave/toggle.js over skin/session.js and adopt.js): on, the page is stamped and
// Violet, Neon motion, Neon drawing and the dark face become the user's own; off gives back what they replaced.
import { test, beforeEach } from 'node:test';
import assert from 'node:assert/strict';
import { createStubElement } from '../../helpers/dom.js';
import { installSkinPage, themedApp } from '../../helpers/skinToggleRig.js';

let doc, store, toasts;
beforeEach(() => ({ doc, store, toasts } = installSkinPage({ theme: 'light' })));

const { toggleRetrowave, retrowaveActive } = await import('../../../js/ui/retrowave/toggle.js');
const { aquaActive } = await import('../../../js/ui/aqua/toggle.js');
const { motionPrefs, setMotionPrefs, reloadMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');
const { activateShow, heldShow } = await import('../../../js/ui/logo/stageTrigger.js');
const { publish: emit, EVENTS } = await import('../../../js/eventBus/appBus.js');
const { OFF_TOAST } = await import('../../../js/ui/retrowave/rules.js');

const makeApp = (over = {}) => themedApp(doc, { accent: 'blue', theme: 'light' }, over);

test('on: stamped, Violet, Neon and dark stored as the user\'s; off gives every one back', async () => {
  reloadMotionPrefs();
  const app = makeApp();
  assert.equal(await toggleRetrowave(app), true);
  assert.equal(retrowaveActive(), true);
  assert.deepEqual(app.calls, [['accent', 'violet'], ['theme', 'dark']]);
  assert.equal(motionPrefs().mode, 'neon');
  assert.equal(motionPrefs().drawing, 'neon');
  assert.equal(await toggleRetrowave(app), false);
  assert.deepEqual(app.calls.slice(2), [['accent', 'blue'], ['theme', 'light']]);
  assert.equal(motionPrefs().mode, 'particles');
  assert.equal(motionPrefs().drawing, 'particles');
});

test('already dark stays dark and is not switched back; a face picked under the skin stands', async () => {
  const dark = makeApp();
  dark.accents.themeMode = 'dark';
  doc.documentElement.setAttribute('data-theme', 'dark');
  await toggleRetrowave(dark);
  await toggleRetrowave(dark);
  assert.ok(!dark.calls.some(([k]) => k === 'theme'));
  const own = makeApp();
  await toggleRetrowave(own);
  own.accents.setThemeMode('system');
  await toggleRetrowave(own);
  assert.deepEqual(own.calls.filter(([k]) => k === 'theme').at(-1), ['theme', 'system']);
});

test('the word toasts each way and takes the page from another skin; the hold needs all four', async () => {
  reloadMotionPrefs();
  const app = makeApp();
  assert.equal(await activateShow('someFruitCompany', app), true);
  assert.equal(await activateShow('retrowave', app), true);
  assert.equal(aquaActive(), false, 'one skin at a time');
  assert.equal(retrowaveActive(), true);
  assert.equal(toasts.at(-1), 'Secret is activated');
  assert.equal(heldShow(app), 'retrowave', 'violet, Neon, Neon-drawn and dark: the hold turns it off');
  setMotionPrefs({ drawing: 'particles' });
  assert.equal(heldShow(app), 'neonOn', 'another line drawing is the neon show');
  setMotionPrefs({ drawing: 'neon' });
  assert.equal(await activateShow('retrowave', app), false);
  assert.equal(toasts.at(-1), OFF_TOAST);
});

test('on, the mark (an orange laser S letter over a pink grid floor on violet) and every glyph wear the neon art and the favicon the retrowave mark; off puts the app\'s own back', async () => {
  const { icon } = await import('../../../js/ui/icons.js');
  const logo = createStubElement('svg');
  logo.innerHTML = '<rect/>';
  doc.body.querySelector = (sel) => (sel === 'svg.app-logo' ? logo : null);
  doc.body.querySelectorAll = () => [];
  const app = makeApp({ accent: 'violet' });
  await toggleRetrowave(app);
  assert.match(logo.innerHTML, /<path d="M[^"]+C[^"]+" stroke="#ff8c2b"/, 'an S letter, curved, as an orange laser');
  assert.match(logo.innerHTML, /<path d="M32 37L[^"]*" stroke="#ff4fd8"/, 'over a pink grid floor');
  assert.doesNotMatch(logo.innerHTML, /<polyline/, 'no point path');
  assert.ok(logo.innerHTML.indexOf('M32 37L') < logo.innerHTML.indexOf('#ff8c2b'), 'the grid beneath, the S on top');
  assert.match(logo.innerHTML, /#7c3aed/, 'on a violet panel, the accent');
  assert.match(icon('pencil'), /rw-neon/, 'a glyph assembled now is the neon tube');
  emit(EVENTS.accentChanged, '#ff8800');
  assert.match(logo.innerHTML, /#ff8800/, 'an accent pick re-lights the mark');
  await toggleRetrowave(app);
  assert.equal(logo.innerHTML, '<rect/>');
  assert.doesNotMatch(icon('pencil'), /rw-neon/);
});

test('an open picture is left as it is: the scene fills an empty editor only, as every secret does', async () => {
  const saved = [];
  for (const over of [{}, { temporary: true }, { incognito: true }]) {
    saved.length = 0;
    const keep = makeApp({ activeProjectId: 'p1', image: { width: 10, height: 10 } });
    keep.storage = { incognito: false, temporary: false, store: { list: () => [], getMeta: () => ({ name: 'mine' }) },
      save: () => saved.push('save'), newTemporary() { saved.push('new'); keep.image = null; }, ...over };
    await toggleRetrowave(keep);
    assert.deepEqual(saved, [], `${Object.keys(over)[0] ?? 'saved'}: nothing saved or cleared for the scene`);
    assert.deepEqual(keep.image, { width: 10, height: 10 }, 'the picture stays');
    await toggleRetrowave(keep);
  }
});
