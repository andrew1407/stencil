// The composer's keys and its attachment chips (js/ui/chat/composer/chatComposer.js wireChatComposer,
// chatAttachmentChips.js): Enter sends, except with Shift or while an IME composes; a chip prints its file's name as text.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../../helpers/dom.js';

const doc = installDom({}, { window: { addEventListener() {}, removeEventListener() {} }, matchMedia: () => ({ matches: false }) });
const { wireChatComposer } = await import('../../../../js/ui/chat/composer/chatComposer.js');
const { chatAttachmentChips } = await import('../../../../js/ui/chat/composer/chatAttachmentChips.js');
const { setMotionPrefs } = await import('../../../../js/ui/motion/motionPrefs.js');
setMotionPrefs({ mode: 'none' });

const composer = ({ sending = false, voice = null } = {}) => {
  const els = { input: createStubElement('textarea'), sendBtn: createStubElement('button'),
    attachBtn: createStubElement('button'), attachInput: createStubElement('input') };
  const sent = [], attached = [];
  const state = { sending, aborted: 0, typed: 0 };
  wireChatComposer(els, {
    isSending: () => state.sending, abort: () => { state.aborted += 1; }, submit: (text) => sent.push(text),
    attachFiles: async (files) => attached.push(files), onInput: () => { state.typed += 1; }, voice,
  });
  const key = (key, extra = {}) => {
    const ev = { key, prevented: false, stopped: false, preventDefault() { ev.prevented = true; }, stopPropagation() { ev.stopped = true; }, ...extra };
    els.input.dispatch('keydown', ev);
    return ev;
  };
  return { ...els, sent, attached, state, key };
};

// [what was pressed, the event's extras, whether the message goes]
const ENTERS = [
  ['Enter', {}, true],
  ['Shift+Enter (a new line)', { shiftKey: true }, false],
  ['Enter confirming an IME candidate', { isComposing: true }, false],
  ['Shift+Enter while composing', { shiftKey: true, isComposing: true }, false],
];
for (const [name, extra, goes] of ENTERS) {
  test(`${name} ${goes ? 'sends the trimmed text and empties the field' : 'sends nothing and is left to the field'}`, () => {
    const c = composer();
    c.input.value = '  crop it  ';
    const ev = c.key('Enter', extra);
    assert.deepEqual(c.sent, goes ? ['crop it'] : []);
    assert.equal(ev.prevented, goes);
    assert.equal(c.input.value, goes ? '' : '  crop it  ');
  });
}

test('Enter sends nothing from an empty field or while a turn is in flight, and keeps the draft', () => {
  const empty = composer();
  empty.input.value = '   ';
  empty.key('Enter');
  const busy = composer({ sending: true });
  busy.input.value = 'again';
  busy.key('Enter');
  assert.deepEqual([empty.sent, busy.sent], [[], []]);
  assert.equal(busy.input.value, 'again', 'the draft waits for the turn to end');
});

test('Escape ends dictation and goes no further; with nothing listening it is left alone', () => {
  let toggled = 0;
  const voice = { isListening: () => true, isOn: () => true, toggleListening: () => { toggled += 1; }, toggleMode() {} };
  const live = composer({ voice }).key('Escape');
  assert.deepEqual([toggled, live.prevented, live.stopped], [1, true, true]);
  const idle = composer({ voice: { ...voice, isListening: () => false } }).key('Escape');
  assert.deepEqual([toggled, idle.prevented, idle.stopped], [1, false, false]);
});

test('the paperclip opens the file field, and a picked file is attached once and the field emptied', async () => {
  const c = composer();
  let opened = 0;
  c.attachInput.click = () => { opened += 1; };
  c.attachBtn.dispatch('click');
  const target = { files: [{ name: 'a.png' }], value: 'C:\\fakepath\\a.png' };
  c.attachInput.dispatch('change', { target });
  await Promise.resolve();
  assert.equal(opened, 1);
  assert.deepEqual(c.attached, [[{ name: 'a.png' }]]);
  assert.equal(target.value, '', 'so picking the same file again is a change');
  c.input.dispatch('input');
  assert.equal(c.state.typed, 1);
});

test('an attachment chip prints a hostile file name as text', () => {
  const hostile = '<img src=x onerror=alert(1)>.png';
  const markup = [];
  const tracked = (tag) => {
    const el = createStubElement(tag);
    let html = '';
    Object.defineProperty(el, 'innerHTML', { get: () => html, set: (v) => { html = String(v); markup.push(html); } });
    return el;
  };
  doc.createElement = tracked;
  const row = createStubElement('div');
  chatAttachmentChips(row, { attachments: [
    { name: hostile, kind: 'image', dataUrl: 'data:image/png;base64,AA==' },
    { name: hostile, kind: 'video', frames: ['data:image/png;base64,AA==', 'data:image/png;base64,AA=='] },
  ] });
  doc.createElement = (tag) => createStubElement(tag);
  assert.equal(row.children.length, 2);
  assert.ok(markup.length > 0 && markup.every((m) => !m.includes('<img')), 'the only markup is the remove glyph');
  const names = row.children.map((chip) => chip.children.find((c) => c.className === 'chat-attach-name'));
  assert.deepEqual(names.map((n) => n.textContent), [hostile, `${hostile} (2 frames)`]);
  assert.deepEqual(row.children.map((chip) => chip.children[0].alt), [hostile, hostile], 'the thumbnail names it as an attribute');
});
