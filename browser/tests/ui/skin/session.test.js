// A skin session's toggle (js/ui/skin/session.js, ui/logo/stageTrigger.js): a switch from one skin to another is one
// flood, not the old skin's flood and then the new one's; and a toggle asked while one still lands waits for it, so
// a quick second press never adopts the skin's own look as the user's. A skin re-dressed for an accent rides its flood.
import { test, beforeEach } from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';
import { installMemoryStorage } from '../../helpers/memoryStorage.js';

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
  await new Promise((r) => setTimeout(r, 20));
  assert.deepEqual(order, ['alone', 'palette', 'ground']);
  joinSwap(() => order.push('after'));
  assert.equal(order.at(-1), 'after', 'once captured, a write is the page\'s own again');
});
