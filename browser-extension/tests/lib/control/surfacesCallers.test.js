// Every menu, flyout and dialog that plays the dust, and the control each one aims it at — read off
// the cloud each one leaves on <body> (disintegrate.js `__cloud`: every mote lands on the point) —
// plus the hidden/unhidden ordering around a flight and the genie/grow fallback where no dust flies.
import test from 'node:test';
import assert from 'node:assert';
import { installPopupRig } from '../../helpers/popupRig.js';
import { stubEl } from '../../helpers/domStub.js';
import { SURFACE_SPREAD, centerOf, GENIE_OUT_MS } from '../../../src/lib/motion.js';
import { applyGenieVars } from '../../../src/lib/motion/genie/vars.js';
import { createActionMenu } from '../../../src/lib/control/actionMenu.js';
import { showMenu, hideMenu, menuDustPoint } from '../../../src/lib/control/dropdownMenu.js';
import { createMsgMenu } from '../../../src/lib/chat/msgMenu.js';
import { openPanelDialog } from '../../../src/popup/editor/dialogShell.js';
import { confirmDialog } from '../../../src/options/confirmDialog.js';
import { wireComposerMenu } from '../../../src/popup/assistant/composerMenu.js';

const BOX = { left: 100, top: 100, right: 300, bottom: 220, width: 200, height: 120 };
const ZERO = { left: 0, top: 0, right: 0, bottom: 0, width: 0, height: 0 };
// A surface measured like a real one: display:none (hidden) has no box.
const surface = (tag = 'div') => {
  const el = stubEl(tag);
  el.hidden = true;
  el.getBoundingClientRect = () => (el.hidden ? ZERO : BOX);
  return el;
};
const control = (rect) => stubEl('button', { rect: { ...rect, right: rect.left + rect.width, bottom: rect.top + rect.height } });
const clouds = (rig) => [...new Set(rig.doc.body.children)].filter((c) => /disintegrate-host/.test(c.className));
const lastCloud = (rig, kind) => clouds(rig).filter((c) => c.className.includes(kind)).at(-1)?.__cloud;
// Every mote of the cloud lands on `p`, up to the fan.
const aimedAt = (cloud, p, label) => {
  assert.ok(cloud && cloud.motes.length > 50, `${label}: a cloud was played`);
  for (const m of cloud.motes) {
    assert.ok(Math.abs(m.x + m.dx - p.x) <= SURFACE_SPREAD / 2 + 1 && Math.abs(m.y + m.dy - p.y) <= SURFACE_SPREAD / 2 + 1,
      `${label}: a mote lands at (${m.x + m.dx}, ${m.y + m.dy}), not ${JSON.stringify(p)}`);
  }
};
const withRig = async (fn, motion = null) => {
  const rig = installPopupRig();
  globalThis.requestAnimationFrame = () => 0;   // the clouds' frames never run: only where they aim is read
  if (motion) globalThis.StencilMotion = motion;
  try { await fn(rig); } finally { delete globalThis.StencilMotion; await new Promise((r) => setImmediate(r)); rig.restore(); }
};
const MODE = (mode) => ({ get: () => mode, particles: () => false, reduced: () => false, style: () => null });

test('the row ⋯ menu forms from — and comes apart into — its own control, and a close is synchronous', () => withRig((rig) => {
  const menuEl = surface();
  const menu = createActionMenu({ menuEl, doc: rig.doc, win: rig.win });
  menu.openAt(50, 60, () => {});
  aimedAt(lastCloud(rig, 'dust-forming'), { x: 50, y: 60 }, 'a menu opened at a point');
  menu.close();
  assert.equal(menuEl.hidden, true);
  aimedAt(lastCloud(rig, 'dust-leaving'), { x: 50, y: 60 }, 'its close, dusted while still measurable');
  const btn = control({ left: 300, top: 150, width: 20, height: 20 });
  menu.openAnchored(btn, () => {});
  aimedAt(lastCloud(rig, 'dust-forming'), centerOf(btn), 'a ⋯-anchored menu');
}));

test('a flyout aims at its row\'s ▸ caret, the row\'s centre only when the caret is missing', () => withRig((rig) => {
  const menu = createActionMenu({ menuEl: surface(), doc: rig.doc, win: rig.win });
  for (const caret of [true, false]) {
    const wrap = menu.submenu('', 'Open in', []);
    const [head, fly] = wrap.children;
    head.rect = { left: 10, top: 10, right: 110, bottom: 30, width: 100, height: 20 };
    const caretEl = control({ left: 96, top: 14, width: 12, height: 12 });
    head.querySelector = (sel) => (sel === '.caret' && caret ? caretEl : null);
    fly.getBoundingClientRect = () => BOX;
    const point = caret ? centerOf(caretEl) : centerOf(head);
    wrap.fire('mouseenter');
    aimedAt(lastCloud(rig, 'dust-forming'), point, caret ? 'the flyout from its caret' : 'the flyout from its row');
    wrap.fire('mouseleave');
    aimedAt(lastCloud(rig, 'dust-leaving'), point, 'and back into it');
  }
}));

test('an enhanced select\'s list pours out of its trigger\'s caret and back into the box it was placed against', () => withRig((rig) => {
  const trigger = control({ left: 20, top: 20, width: 160, height: 28 });
  const list = surface('ul');
  list.parentElement = stubEl('div');
  list.offsetWidth = 200; list.offsetHeight = 120;
  showMenu(list, trigger);
  const caret = menuDustPoint(trigger);
  aimedAt(lastCloud(rig, 'dust-forming'), caret, 'the list');
  hideMenu(list);
  aimedAt(lastCloud(rig, 'dust-leaving'), caret, 'its close');
}));

test('the message menu forms at the point it opened and leaves into it', () => withRig((rig) => {
  const m = createMsgMenu({ doc: rig.doc });
  m.el.getBoundingClientRect = () => (m.el.hidden ? ZERO : BOX);
  m.openFor({ role: 'assistant', text: 't' }, { x: 33, y: 44, viewport: { width: 800, height: 600 } });
  aimedAt(lastCloud(rig, 'dust-forming'), { x: 33, y: 44 }, 'the message menu');
  m.close();
  aimedAt(lastCloud(rig, 'dust-leaving'), { x: 33, y: 44 }, 'its close');
}));

test('the panel dialog and the options confirm form from their anchor and unmount at once into it', () => withRig(async (rig) => {
  const make = rig.doc.createElement;
  rig.doc.createElement = (t) => Object.assign(make(t), { rect: BOX });
  const anchor = control({ left: 400, top: 20, width: 24, height: 24 });
  const done = openPanelDialog({ anchor, build: (finish) => { const b = stubEl('button'); b.finish = finish; return [b]; } });
  const back = rig.doc.body.children.find((c) => c.classList.contains('dialog-back'));
  aimedAt(lastCloud(rig, 'dust-forming'), centerOf(anchor), 'the panel dialog');
  back.children[0].children[0].finish(true);
  assert.equal(await done, true);
  assert.equal(back.removed, true, 'removed on the frame its dust took over');
  aimedAt(lastCloud(rig, 'dust-leaving'), centerOf(anchor), 'its close');

  const box = rig.byId('confirm-overlay').querySelector('.confirm-box');
  box.rect = BOX;
  const answer = confirmDialog('Clear?', anchor);
  aimedAt(lastCloud(rig, 'dust-forming'), centerOf(anchor), 'the confirm');
  rig.byId('confirm-yes').fire('click');
  assert.equal(await answer, true);
  assert.equal(rig.byId('confirm-overlay').hidden, true);
  aimedAt(lastCloud(rig, 'dust-leaving'), centerOf(anchor), 'its close');
}));

// No dust: Transition grows each dialog out of its anchor (its CSS flight) and unmounts only as it lands.
test('with no dust, the dialogs grow from — and back into — their anchor, and unmount as they land', (t) => withRig(async (rig) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const make = rig.doc.createElement;
  rig.doc.createElement = (tag) => Object.assign(make(tag), { rect: BOX });
  const anchor = control({ left: 400, top: 20, width: 24, height: 24 });
  const expected = stubEl('div');
  applyGenieVars(expected, BOX, anchor.getBoundingClientRect());
  const done = openPanelDialog({ anchor, build: (finish) => { const b = stubEl('button'); b.finish = finish; return [b]; } });
  const back = rig.doc.body.children.find((c) => c.classList.contains('dialog-back'));
  const box = back.children[0];
  assert.ok(box.classList.contains('genie-in'), 'it grows in');
  assert.ok(Object.keys(expected.style.props).length > 0);
  assert.deepEqual(box.style.props, expected.style.props, 'from its anchor');
  box.children[0].finish(false);
  await done;
  assert.ok(box.classList.contains('genie-out'));
  assert.equal(back.removed, false, 'still flying home');
  t.mock.timers.tick(GENIE_OUT_MS);
  assert.equal(back.removed, true, 'unmounted as it lands');

  // A confirm closed mid-flight settles before the next one unhides its overlay.
  const overlay = rig.byId('confirm-overlay');
  overlay.querySelector('.confirm-box').rect = BOX;
  const first = confirmDialog('One?', anchor);
  rig.byId('confirm-no').fire('click');
  await first;
  assert.equal(overlay.hidden, false, 'still flying home');
  confirmDialog('Two?', anchor);
  assert.equal(overlay.hidden, false, 'the settled close did not hide the new open');
}, MODE('transition')));

// `hidden` is display:none, so there is nothing left to measure once it is set: the composer "…"
// unhides before it forms and hides only after it leaves, and re-closing raises no second cloud.
test('the composer "…" forms from its button once shown, and leaves into it before it hides', () => withRig((rig) => {
  const moreBtn = rig.byId('chat-more-btn');
  moreBtn.rect = { left: 500, top: 560, right: 524, bottom: 584, width: 24, height: 24 };
  const moreMenu = rig.byId('chat-more-menu');
  moreMenu.hidden = true;
  moreMenu.getBoundingClientRect = () => (moreMenu.hidden ? ZERO : BOX);
  wireComposerMenu({ transcriptEl: stubEl('div'), gearTip: { wire() {}, hide() {}, setBlocked() {} }, queueFiles: async () => {}, state: { busy: false } });
  moreBtn.fire('click', { stopPropagation() {} });
  aimedAt(lastCloud(rig, 'dust-forming'), centerOf(moreBtn), 'the composer menu');
  rig.doc.fire('keydown', { key: 'Escape' });
  assert.equal(moreMenu.hidden, true);
  aimedAt(lastCloud(rig, 'dust-leaving'), centerOf(moreBtn), 'its close');
  const before = clouds(rig).length;
  rig.doc.fire('keydown', { key: 'Escape' });
  assert.equal(clouds(rig).length, before, 'closing a closed menu plays nothing');
}));
