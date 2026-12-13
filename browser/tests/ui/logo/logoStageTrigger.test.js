// The hold on the header mark and the pink edit (js/ui/logo/stageTrigger.js): the hold opens the
// accent's show without cycling the accent, and the pink show tints the page and draws its heart.
import { test, beforeEach } from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';

let doc, body, toasts;
const setup = () => {
  toasts = [];
  body = createStubElement('body');
  const balloon = createStubElement('stencil-notifications', {
    notify: (msg, type, opts) => toasts.push({ msg, type, opts }),
  });
  doc = installDom({ body, getElementById: (id) => (id === 'notify-balloon' ? balloon : null) });
  globalThis.window = globalThis.window || {};
  globalThis.innerWidth = 1000; globalThis.innerHeight = 600;
  globalThis.requestAnimationFrame = () => 1;
  globalThis.cancelAnimationFrame = () => {};
  globalThis.performance = { now: () => 0 };
};
beforeEach(setup);

const { wireLogoHold, heldShow, activateShow, pinkVibe } = await import('../../../js/ui/logo/stageTrigger.js');
const { logoStageOpen, closeLogoStage } = await import('../../../js/ui/logo/stage.js');
const { STAGE } = await import('../../../js/ui/logo/stageRules.js');
const { setMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');

// A logo whose wrap is its own element, as .app-logo-wrap is in the topbar.
const makeLogo = () => {
  const wrap = createStubElement('span', { getBoundingClientRect: () => ({ left: 8, top: 8, width: 32, height: 32 }) });
  const logo = createStubElement('svg', { closest: () => wrap });
  return { logo, wrap };
};
const press = (wrap, ev = {}) => wrap.dispatch('pointerdown', { button: 0, clientX: 20, clientY: 20, ...ev });

test('the hold opens the accent\'s show, and the release cannot reach the accent cycle', (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const { logo, wrap } = makeLogo();
  const app = { accent: 'violet', customAccent: null };
  wireLogoHold(logo, app);
  press(wrap);
  t.mock.timers.tick(STAGE.holdMs);
  assert.equal(logoStageOpen(), true, 'held long enough: the show is up');
  assert.equal(toasts.length, 1);
  assert.equal(toasts[0].msg, STAGE.toast);
  assert.equal(toasts[0].opts.shine, true, 'the notice wears its lit border');
  // The click that follows the hold is taken before the logo's own handler sees it.
  let reached = false;
  const swallow = wrap.listeners.click?.[0];
  assert.ok(swallow, 'a one-shot click guard is armed');
  swallow({ preventDefault() {}, stopImmediatePropagation() { reached = true; } });
  assert.equal(reached, true, 'the click is stopped, so no accent cycle follows');
  closeLogoStage();
});

test('a hold given its own onHold fires that instead of a show, after its own holdMs', (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const { logo, wrap } = makeLogo();
  let held = 0;
  wireLogoHold(logo, { accent: 'violet', customAccent: null }, { holdMs: 300, onHold: () => held++ });
  press(wrap);
  t.mock.timers.tick(299);
  assert.equal(held, 0);
  t.mock.timers.tick(1);
  assert.equal(held, 1);
  assert.equal(logoStageOpen(), false, 'no show: the hold was the caller\'s');
  assert.ok(wrap.listeners.click?.[0], 'the click that follows is still swallowed');
});

test('a short press, a drag and a modified press all open nothing', (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const { logo, wrap } = makeLogo();
  wireLogoHold(logo, { accent: 'violet', customAccent: null });

  press(wrap); wrap.dispatch('pointerup'); t.mock.timers.tick(STAGE.holdMs);
  assert.equal(logoStageOpen(), false, 'let go too soon');

  press(wrap); wrap.dispatch('pointermove', { clientX: 60, clientY: 20 }); t.mock.timers.tick(STAGE.holdMs);
  assert.equal(logoStageOpen(), false, 'dragged off the mark');

  press(wrap); wrap.dispatch('pointerleave'); t.mock.timers.tick(STAGE.holdMs);
  assert.equal(logoStageOpen(), false, 'pointer left');

  press(wrap, { altKey: true }); t.mock.timers.tick(STAGE.holdMs);
  assert.equal(logoStageOpen(), false, 'Alt belongs to the accent menu');
  assert.equal(toasts.length, 0);
});

test('an accent whose show wants another motion mode holds nothing', (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const { logo, wrap } = makeLogo();
  const app = { accent: 'crimson', customAccent: null };   // fire, but the mode is dust
  assert.equal(heldShow(app), null);
  wireLogoHold(logo, app);
  press(wrap);
  t.mock.timers.tick(STAGE.holdMs);
  assert.equal(logoStageOpen(), false);
  assert.equal(toasts.length, 0, 'nothing happened, so nothing is announced');
});

// Grey is the one colour two rows share, and the interface animation alone tells them apart.
test('grey holds the dust show while the interface moves, and the skin while it is still', () => {
  const app = { accent: 'grey', customAccent: null };
  setMotionPrefs({ mode: 'particles', drawing: false });
  assert.equal(heldShow(app), 'dustySpot', 'dust flying: the dust show, whatever the pen does');
  setMotionPrefs({ mode: 'none', drawing: true });
  assert.equal(heldShow(app), 'webcore', 'interface still: the skin, and never a dead hold');
  setMotionPrefs({ mode: 'particles', drawing: true });
});

test('the pink show tints the page and adds the heart as one step', async () => {
  const calls = [];
  const app = {
    image: { width: 400, height: 300 },
    settings: { setFilter: (next, opts) => calls.push(['filter', next, opts]) },
    export: { installLayout: (data, opts) => { calls.push(['layout', data, opts]); return true; } },
  };
  assert.equal(await pinkVibe(app), true);
  assert.deepEqual(calls[0], ['filter', { filter: 'custom', filterColor: STAGE.pink.tint }, { history: false }],
    'the tint records no step of its own');
  const [, data, opts] = calls[1];
  assert.deepEqual(opts, { mode: 'combine', history: true }, 'one undoable step, kept beside what is there');
  assert.equal(data.lines.length, 1);
  assert.equal(data.lines[0].locked, true);
  assert.equal(data.lines[0].fillColor, STAGE.pink.heartFill);
  assert.equal(data.imageWidth, 400);
});

test('the pink show makes itself a page when the editor is empty', async (t) => {
  const calls = [];
  // The real createBlankImage and load path; the browser's scratch canvas, file reader and
  // decode are the boundary: the fill is recorded as painted, the decode stands in for the settle.
  const saved = { FileReader: globalThis.FileReader, Image: globalThis.Image };
  t.after(() => Object.assign(globalThis, saved));
  const ctx = { fillRect() { calls.push(['blank', ctx.fillStyle]); } };
  doc.createElement = (tag) => createStubElement(tag, tag === 'canvas' ? { getContext: () => ctx, toBlob: (cb) => cb({}) } : {});
  globalThis.FileReader = class {
    readAsDataURL(file) { calls.push(['load', file.name]); this.onload({ target: { result: 'data:image/png;base64,' } }); }
  };
  globalThis.Image = class { set src(_) { app.image = { width: 200, height: 200 }; } };
  const app = {
    image: null, pageSize: 'A4', imageFilter: 'none', activeProjectId: null,
    storage: { incognito: false, temporary: true, promoteTemporaryToProject() {} },
    tabs: { reportActive() {} },
    settings: { setImageFilter: () => {}, setFilter: () => {} },
    export: { installLayout: () => true },
  };
  assert.equal(await pinkVibe(app), true);
  assert.deepEqual(calls[0], ['blank', STAGE.pink.blank]);
  assert.match(calls[1][1], /^blank-\d+x\d+\.png$/, 'the page goes through the ordinary load');
  assert.equal(app.image.width, 200);
});

test('every activation is gated: nothing runs while a stage is already up', () => {
  const app = { accent: 'violet', customAccent: null };
  assert.equal(activateShow('neonOn', app), true);
  assert.equal(activateShow('makeSomeSunshine', app), false);
  assert.equal(activateShow('nosuch', app), false);
  assert.equal(toasts.length, 1, 'only the one that ran spoke');
  closeLogoStage();
});

test('every skin effect has its session, and every session is a skin effect: one list of names', async () => {
  const { SKIN_NAMES, loadSkin } = await import('../../../js/ui/skin/load.js');
  const { SKINS } = await import('../../../js/ui/logo/stageRules.js');
  assert.deepEqual([...SKIN_NAMES].sort(), [...SKINS].sort());
  for (const name of SKIN_NAMES) assert.equal((await loadSkin(name)).name, name);
});

