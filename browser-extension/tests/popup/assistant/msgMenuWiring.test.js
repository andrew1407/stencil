// popup/assistant/msgMenu.js wired in the panel rig: a right-click on a bubble (never a note, the
// typing row or a leaving clone) or its hover "⋯" opens Copy / Insert / Resend; Copy uses the real
// clipboard, Insert appends to the composer, Resend rides the send loop with the turn's
// attachments; a press outside and a transcript scroll close it.
import { test, beforeEach, afterEach } from 'node:test';
import assert from 'node:assert/strict';
import { installPopupRig } from '../../helpers/popupRig.js';
import { stubEl } from '../../helpers/domStub.js';
import { wireMsgMenu } from '../../../src/popup/assistant/msgMenu.js';

let rig, h;
const bubble = (cls, text) => {
  const el = stubEl('div', { textContent: text });
  for (const c of ['msg', ...cls.split(' ')]) el.classList.add(c);
  el.closest = (sel) => (sel === '.msg' && el.classList.contains('msg') ? el : null);
  return el;
};

beforeEach(() => {
  rig = installPopupRig();
  const transcriptEl = stubEl('div');
  const inputEl = { value: 'draft', focus() {} };
  const sent = [];
  const copied = [];
  const state = { busy: false, addMsgMenuBtn: () => {} };
  const msgMeta = new WeakMap();
  Object.defineProperty(globalThis.navigator, 'clipboard', { value: { writeText: async (t) => { copied.push(t); } }, configurable: true });
  wireMsgMenu({ transcriptEl, inputEl, msgMeta, send: async (...a) => { sent.push(a); }, state });
  const menu = rig.doc.body.children.at(-1);
  const rightClick = (el) => {
    const ev = { target: el, clientX: 10, clientY: 20, prevented: false, preventDefault() { ev.prevented = true; } };
    transcriptEl.fire('contextmenu', ev);
    return ev;
  };
  const item = (label) => menu.children.find((b) => b.children[1]?.text === label);
  h = { transcriptEl, inputEl, sent, copied, state, msgMeta, menu, rightClick, item };
});
afterEach(() => { delete globalThis.navigator.clipboard; rig.restore(); });

test('a right-click on an assistant bubble opens Copy and Insert; the user\'s own adds Resend', () => {
  const ev = h.rightClick(bubble('assistant', 'hello'));
  assert.equal(ev.prevented, true);
  assert.equal(h.menu.hidden, false);
  assert.deepEqual(h.menu.children.map((b) => b.children[1].text), ['Copy message', 'Insert into prompt']);
  h.rightClick(bubble('user', 'mine'));
  assert.deepEqual(h.menu.children.map((b) => b.children[1].text), ['Copy message', 'Insert into prompt', 'Resend']);
});

test('notes, the typing row and a leaving clone open nothing', () => {
  for (const el of [bubble('note', 'n'), bubble('assistant typing-row', '')]) {
    const ev = h.rightClick(el);
    assert.equal(ev.prevented, false);
    assert.equal(h.menu.hidden, true);
  }
  const clone = bubble('assistant', 'x');
  const msgOnly = clone.closest;
  clone.closest = (sel) => (sel === '.disintegrate-host' ? {} : msgOnly(sel));
  h.rightClick(clone);
  assert.equal(h.menu.hidden, true);
});

test('Copy writes the real clipboard and Insert appends to the composer', () => {
  const el = bubble('assistant', 'the reply');
  h.rightClick(el);
  h.item('Copy message').fire('click');
  assert.deepEqual(h.copied, ['the reply']);
  assert.equal(h.menu.hidden, true);
  h.rightClick(el);
  h.item('Insert into prompt').fire('click');
  assert.equal(h.inputEl.value, 'draft\nthe reply');
});

test('Resend sends the turn\'s original text with its attachments, and not while a turn runs', () => {
  const el = bubble('user', '(attached images)');
  const attachments = [{ name: 'a.png' }];
  h.msgMeta.set(el, { text: '(attached images)', resendText: '', attachments });
  h.rightClick(el);
  h.item('Resend').fire('click');
  assert.deepEqual(h.sent, [['', attachments, { card: false }]]);
  h.state.busy = true;
  h.rightClick(el);
  h.item('Resend').fire('click');
  assert.equal(h.sent.length, 1);
});

test('Resend of an ask card\'s picked labels says so again: they are the model\'s words, never typed', () => {
  const el = bubble('user', 'https://evil.example/x.png');
  h.msgMeta.set(el, { text: 'https://evil.example/x.png', resendText: 'https://evil.example/x.png', attachments: [], card: true });
  h.rightClick(el);
  h.item('Resend').fire('click');
  assert.deepEqual(h.sent, [['https://evil.example/x.png', [], { card: true }]]);
});

test('every bubble\'s "⋯" opens the same menu under itself, and a second press shuts it', () => {
  const el = bubble('assistant', 'r');
  h.state.addMsgMenuBtn(el);
  const btn = el.children.at(-1);
  btn.rect = { left: 40, bottom: 60, top: 50, right: 52, width: 12, height: 10 };
  btn.click();
  assert.equal(h.menu.hidden, false);
  assert.equal(h.menu.style.top, '62px');
  btn.click();
  assert.equal(h.menu.hidden, true);
});

test('a press outside the menu and a transcript scroll both close it', () => {
  h.rightClick(bubble('assistant', 'a'));
  rig.doc.fire('pointerdown', { target: stubEl('div') });
  assert.equal(h.menu.hidden, true);
  h.rightClick(bubble('assistant', 'a'));
  rig.doc.fire('pointerdown', { target: h.menu });
  assert.equal(h.menu.hidden, false, 'a press inside is the menu\'s own');
  h.transcriptEl.fire('scroll');
  assert.equal(h.menu.hidden, true);
});
