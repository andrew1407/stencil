// popup/assistant/turnRunner.js over a real transcript (transcript.js) in the panel rig: the user's
// attachments paint as their own strip above their message, the turn records its original text
// and attachments for Resend, every bubble but a note grows the "⋯" menu trigger, and the tray
// empties with the send.
import { test, before, after } from 'node:test';
import assert from 'node:assert/strict';
import { installPopupRig } from '../../helpers/popupRig.js';
import { stubEl } from '../../helpers/domStub.js';

let rig, view, send, state, transcriptEl, menuFor, pending;
const trayRepaints = [];
const attachment = { name: 'a<b>.png', index: 2, image: { mediaType: 'image/png', data: 'AAAA' } };

before(async () => {
  rig = installPopupRig();
  const { createTranscript } = await import('../../../src/popup/assistant/transcript.js');
  const { createTurnRunner } = await import('../../../src/popup/assistant/turnRunner.js');
  transcriptEl = stubEl('div');
  transcriptEl.querySelector = () => null;
  const inputEl = { value: '', disabled: false, focus() {} };
  pending = [attachment];
  const tray = { pending, renderTray: () => trayRepaints.push(pending.length), syncClearBtn() {} };
  menuFor = [];
  state = {
    busy: false, llmSettings: null, wipeAfterTurn: false, workingScan: null,
    addMsgMenuBtn: (el) => menuFor.push(el),
    controller: { send: async () => ({ reply: 'ok', cards: [], warnings: [] }), clearConversation() {} },
  };
  view = createTranscript({ sectionEl: stubEl('section'), transcriptEl, inputEl, tray, state });
  ({ send } = createTurnRunner({ sendBtn: stubEl('button'), inputEl, view, tray, renderResult: (r) => view.addMsg('assistant', r.reply), state }));
  await send('look at this');
});
// The transcript re-pins its scroll 220 ms on; the rig outlives that.
after(async () => { await new Promise((r) => setTimeout(r, 300)); rig.restore(); });

test('the attachments render as a thumbnail strip on the user\'s side, above their message', () => {
  const [strip, user] = transcriptEl.children;
  assert.ok(strip.classList.contains('chat-attached'));
  const [img] = strip.children;
  assert.equal(img.className, 'chat-attached-thumb');
  assert.equal(img.src, 'data:image/png;base64,AAAA');
  assert.equal(img.alt, 'a<b>.png', 'the scanned name rides alt only');
  assert.equal(img.innerHTML, '');
  assert.equal(img.getAttribute('data-title'), 'image #2 from the page (a<b>.png)');
  assert.ok(user.classList.contains('msg') && user.classList.contains('user'));
  assert.equal(user.textContent, 'look at this');
});

test('no assistant-side card stands for the user\'s attachment', () => {
  assert.equal(transcriptEl.children.some((c) => c.classList.contains('card')), false);
});

test('the user turn records its typed text and attachments for Resend', () => {
  const user = transcriptEl.children[1];
  assert.deepEqual(view.msgMeta.get(user), { text: 'look at this', resendText: 'look at this', attachments: [attachment] });
});

test('every bubble but a note grows the menu trigger', () => {
  const note = view.addMsg('note', 'a note');
  const reply = transcriptEl.children.find((c) => c.classList.contains('assistant') && !c.removed);
  assert.ok(menuFor.includes(transcriptEl.children[1]) && menuFor.includes(reply));
  assert.equal(menuFor.includes(note), false);
});

test('the send drains the tray and repaints it at once, so no chip survives the send', () => {
  assert.equal(pending.length, 0);
  assert.deepEqual(trayRepaints, [0]);
});
