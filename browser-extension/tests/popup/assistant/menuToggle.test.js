// A ⋯ shuts only the menu it opened: its press is never the outside press that closes the menu
// first, so the click that follows cannot reopen it. Browser twin: projects/window/projectRowMenu.js.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installPopupRig } from '../../helpers/popupRig.js';
import { stubDoc, stubEl, stubWin } from '../../helpers/domStub.js';
import { wireMsgMenu } from '../../../src/popup/assistant/msgMenu.js';
import { wireComposerMenu } from '../../../src/popup/assistant/composerMenu.js';
import { createActionMenu } from '../../../src/lib/control/actionMenu.js';

// A press, then the click it makes, as the browser delivers them.
const pressAndClick = (rig, btn) => { rig.doc.fire('pointerdown', { target: btn }); btn.click(); };

test('the bubble ⋯ toggles its own menu and opens over one a right-click opened', () => {
  const rig = installPopupRig();
  try {
    const transcriptEl = stubEl('div');
    const state = { busy: false, addMsgMenuBtn: () => {} };
    wireMsgMenu({ transcriptEl, inputEl: { value: '', focus() {} }, msgMeta: new WeakMap(), send: async () => {}, state });
    const menu = rig.doc.body.children.at(-1);
    const el = stubEl('div', { textContent: 'hi' });
    el.classList.add('msg');
    el.closest = (sel) => (sel === '.msg' ? el : null);
    state.addMsgMenuBtn(el);
    const btn = el.children.at(-1);
    transcriptEl.fire('contextmenu', { target: el, clientX: 1, clientY: 1, preventDefault() {} });
    assert.equal(menu.hidden, false, 'a right-click opened it');
    pressAndClick(rig, btn);
    assert.equal(menu.hidden, false, 'the ⋯ opens over the right-click menu');
    pressAndClick(rig, btn);
    assert.equal(menu.hidden, true, 'its own ⋯ shuts it, the press not reopening it');
  } finally { rig.restore(); }
});

test('a press anywhere on the composer ⋯, its glyph included, leaves the toggle to its click', () => {
  const rig = installPopupRig();
  try {
    const moreBtn = rig.byId('chat-more-btn');
    const moreMenu = rig.byId('chat-more-menu');
    moreMenu.hidden = true;
    const glyph = stubEl('svg');
    moreBtn.contains = (n) => n === moreBtn || n === glyph;
    wireComposerMenu({ transcriptEl: stubEl('div'), gearTip: { wire() {}, hide() {}, setBlocked() {} }, queueFiles: async () => {}, state: { busy: false } });
    const click = () => moreBtn.fire('click', { stopPropagation() {} });
    click();
    assert.equal(moreMenu.hidden, false);
    rig.doc.fire('pointerdown', { target: glyph });
    assert.equal(moreMenu.hidden, false, 'a press on the glyph is not an outside press');
    click();
    assert.equal(moreMenu.hidden, true, 'the click that follows toggles it shut');
    click();
    rig.doc.fire('pointerdown', { target: stubEl('div') });
    assert.equal(moreMenu.hidden, true, 'an outside press closes it');
    click();
    rig.doc.fire('keydown', { key: 'Escape' });
    assert.equal(moreMenu.hidden, true, 'Escape closes it');
  } finally { rig.restore(); }
});

test('the row ⋯ closes the menu it anchored and re-anchors one opened at a point', () => {
  const doc = stubDoc();
  const menuEl = stubEl();
  menuEl.hidden = true;
  const menu = createActionMenu({ menuEl, doc, win: stubWin() });
  const btn = stubEl('button');
  btn.rect = { left: 300, right: 320, top: 150, width: 20, height: 20 };
  menu.openAt(10, 10, () => {});
  assert.equal(menu.anchor(), null, 'a point-opened menu has no anchor');
  menu.openAnchored(btn, () => {});
  assert.equal(menuEl.hidden, false, 'a ⋯ over a point-opened menu re-anchors it, open');
  assert.equal(menu.anchor(), btn);
  menu.openAt(10, 10, () => {});
  assert.equal(menu.anchor(), null, 'opening at a point clears the anchor');
  assert.equal(btn.classList.contains('active'), false);
  menu.openAnchored(btn, () => {});
  menu.openAnchored(btn, () => {});
  assert.equal(menuEl.hidden, true, 'its own ⋯ closes the menu it anchored');
});
