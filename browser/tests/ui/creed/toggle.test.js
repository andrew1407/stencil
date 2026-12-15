// The creed toggle (js/ui/creed/toggle.js over skin/session.js and adopt.js): on, the page is stamped and Aqua,
// Water motion, Particles drawing and the light face become the user's own; off gives back what they replaced.
import { test, beforeEach } from 'node:test';
import assert from 'node:assert/strict';
import { createStubElement } from '../../helpers/dom.js';
import { installSkinPage, themedApp } from '../../helpers/skinToggleRig.js';

let doc, store, toasts;
beforeEach(() => ({ doc, store, toasts } = installSkinPage({ theme: 'dark' })));

const { toggleCreed, creedActive } = await import('../../../js/ui/creed/toggle.js');
const { destinyActive } = await import('../../../js/ui/destiny/toggle.js');
const { motionPrefs, setMotionPrefs, reloadMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');
const { activateShow, heldShow } = await import('../../../js/ui/logo/stageTrigger.js');
const { matchTypedWord } = await import('../../../js/ui/bindings/keys/typedWords.js');
const { publish: emit, EVENTS } = await import('../../../js/eventBus/appBus.js');
const { OFF_TOAST } = await import('../../../js/ui/creed/rules.js');

const makeApp = (over = {}) => themedApp(doc, { accent: 'crimson', theme: 'dark' }, over);

test('on: stamped, Aqua, Water, Particles and light stored as the user\'s, off gives every one back', async () => {
  reloadMotionPrefs();
  const app = makeApp();
  assert.equal(await toggleCreed(app), true);
  assert.equal(creedActive(), true);
  assert.deepEqual(app.calls, [['accent', 'aqua'], ['theme', 'light']]);
  assert.equal(motionPrefs().mode, 'water');
  assert.equal(motionPrefs().drawing, 'particles');
  assert.equal(await toggleCreed(app), false);
  assert.deepEqual(app.calls.slice(2), [['accent', 'crimson'], ['theme', 'dark']]);
  assert.equal(motionPrefs().mode, 'particles');
});

test('the word toasts each way and takes the page from another skin; the hold needs all four', async () => {
  reloadMotionPrefs();
  const app = makeApp();
  assert.equal(await activateShow('lookOfDestiny', app), true);
  assert.equal(await activateShow('stencilCreed', app), true);
  assert.equal(destinyActive(), false, 'one skin at a time');
  assert.equal(creedActive(), true);
  assert.equal(toasts.at(-1), 'Secret is activated');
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
