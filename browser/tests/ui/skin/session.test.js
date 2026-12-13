// A skin session's toggle (js/ui/skin/session.js, ui/logo/stageTrigger.js): a switch from one skin to another is one
// flood, not the old skin's flood and then the new one's; and a toggle asked while one still lands waits for it, so
// a quick second press never adopts the skin's own look as the user's. A skin re-dressed for an accent rides its flood.
import { test, beforeEach } from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';
import { installMemoryStorage } from '../../helpers/memoryStorage.js';
import { until } from '../../helpers/timers.js';

let doc, floods;
beforeEach(() => {
  globalThis.window ??= new EventTarget();
  installMemoryStorage();
  const balloon = createStubElement('stencil-notifications', { notify: () => {} });
  doc = installDom({
    body: createStubElement('body'),
    getElementById: (id) => (id === 'notify-balloon' ? balloon : null),
    querySelector: () => null,
  });
  doc.documentElement.setAttribute('data-theme', 'light');
  globalThis.matchMedia = () => ({ matches: false });
  floods = 0;
  // The view transition's update runs a frame later, as a browser's does: the stamp lands then.
  doc.startViewTransition = (update) => {
    floods++;
    const done = new Promise((resolve) => setTimeout(() => { update(); resolve(); }, 5));
    return { finished: done, ready: done, updateCallbackDone: done };
  };
});

const { toggleAqua, aquaActive } = await import('../../../js/ui/aqua/toggle.js');
const { webcoreActive } = await import('../../../js/ui/webcore/toggle.js');
const { activateShow } = await import('../../../js/ui/logo/stageTrigger.js');
const { reloadMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');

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

test('switching from one skin to another floods the page once, in the motion it lands on', async () => {
  reloadMotionPrefs();
  const app = makeApp();
  await activateShow('webcore', app);
  floods = 0;
  await activateShow('someFruitCompany', app);
  assert.deepEqual([aquaActive(), webcoreActive()], [true, false]);
  assert.equal(floods, 1, 'webcore\'s still motion left behind: the old skin comes off under the new one\'s flood');
  floods = 0;
  await activateShow('webcore', app);
  assert.equal(floods, 0, 'landing in webcore\'s still motion floods nothing (user report)');
  await activateShow('webcore', app);
});

test('a second toggle asked before the first lands runs after it, and gives the user\'s own look back', async () => {
  reloadMotionPrefs();
  const app = makeApp();
  const first = toggleAqua(app);
  const second = toggleAqua(app);
  assert.equal(await first, true);
  assert.equal(await second, false, 'the second press takes it off again');
  assert.equal(aquaActive(), false);
  assert.deepEqual(app.calls, [['accent', 'blue'], ['accent', 'violet']], 'the user\'s Violet back, not the skin\'s Blue');
});

test('a write joined to a started swap lands inside its update, after the palette, so the flood shows it', async () => {
  reloadMotionPrefs();
  const { themeSwap, joinSwap } = await import('../../../js/ui/motion/surface/themeSwapPlay.js');
  const order = [];
  joinSwap(() => order.push('alone'));
  assert.deepEqual(order, ['alone'], 'with no swap pending it writes at once');
  themeSwap(() => order.push('palette'));
  joinSwap(() => order.push('ground'));
  assert.deepEqual(order, ['alone'], 'the skin\'s ground waits for the update, never in the old picture');
  await until(() => order.length === 3, 'the swap\'s update');
  assert.deepEqual(order, ['alone', 'palette', 'ground']);
  joinSwap(() => order.push('after'));
  assert.equal(order.at(-1), 'after', 'once captured, a write is the page\'s own again');
});

// A skin with a moving ground (creed's sea, playstencil's wave): it stops under the CLI stage and follows the motion setting.
test('a held skin\'s ground is paused and resumed, and motion switched off or on repaints it once', async () => {
  const { createSkinSession, holdSkin, releaseSkin } = await import('../../../js/ui/skin/session.js');
  const { setMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');
  reloadMotionPrefs();
  const seen = [];
  const skin = createSkinSession({
    name: 'moving-test', look: null, offToast: '', favicon: null, scene: null,
    wear: () => seen.push('wear'), shed: () => seen.push('shed'), repaint: () => seen.push('repaint'),
    pause: () => seen.push('pause'), resume: () => seen.push('resume'),
  });
  const app = makeApp();
  await skin.toggle(app, doc, { scene: false, entered: false, store: false, flood: false });
  holdSkin(doc);
  releaseSkin(doc);
  assert.deepEqual(seen, ['wear', 'pause', 'resume']);
  seen.length = 0;
  setMotionPrefs({ mode: 'none' });
  setMotionPrefs({ mode: 'none' });
  assert.deepEqual(seen, ['repaint'], 'repainted standing, once');
  setMotionPrefs({ mode: 'slide' });
  assert.deepEqual(seen, ['repaint', 'repaint'], 'and moving again');
  await skin.toggle(app, doc, { store: false, flood: false });
  seen.length = 0;
  setMotionPrefs({ mode: 'none' });
  assert.deepEqual(seen, [], 'a skin taken off no longer listens');
  reloadMotionPrefs();
});

// A skin inks its header mark with the accent (creed/logo.js, destiny/logo.js write it into SVG markup): what a
// session hands a skin is a colour, whatever the stored accent or an accent event says.
test('a skin is handed a hex for its mark, never the stored accent as it stands', async () => {
  const { createSkinSession } = await import('../../../js/ui/skin/session.js');
  const { publish, EVENTS } = await import('../../../js/eventBus/appBus.js');
  const { creedLogoArt, CREED_LOGO } = await import('../../../js/ui/creed/logo.js');
  const { destinyLogoArt, DESTINY_LOGO } = await import('../../../js/ui/destiny/logo.js');
  reloadMotionPrefs();
  const hostile = '"/><image href="http://192.168.0.1/x"/>';
  const inked = [];
  const skin = createSkinSession({
    name: 'mark-test', look: null, offToast: '', favicon: null, scene: null,
    wear: (_app, _doc, { hex }) => inked.push(hex), repaint: (_doc, { hex }) => inked.push(hex), shed() {},
  });
  const app = makeApp();
  app.customAccent = hostile;
  await skin.toggle(app, doc, { scene: false, entered: false, store: false, flood: false });
  publish(EVENTS.accentChanged, hostile);
  publish(EVENTS.accentChanged, '#ABC');
  assert.equal(inked.length, 3);
  for (const hex of inked) assert.match(hex, /^#[0-9a-f]{6}$/);
  assert.equal(inked[2], '#aabbcc', 'a custom colour is kept, normalised');
  for (const art of [creedLogoArt(CREED_LOGO.inner, inked[0]), destinyLogoArt(DESTINY_LOGO.inner, inked[1])]) {
    assert.ok(art.includes(inked[0]) && !art.includes('192.168.0.1'), 'the mark is inked in that colour alone');
  }
  await skin.toggle(app, doc, { store: false, flood: false });
});
