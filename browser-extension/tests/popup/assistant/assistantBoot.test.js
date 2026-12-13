// The Assistant section booted in the panel rig (popup/assistant.js over ./assistant/*): the …
// trigger gains its glyph beside the status dot it already holds, the composer — not the
// section — is the drop target, cued by its own overlay, and the reveal mask leaves the dust alone.
import { test, before, after } from 'node:test';
import assert from 'node:assert/strict';
import { installPopupRig } from '../../helpers/popupRig.js';
import { icon } from '../../../src/lib/icons.js';
import { stubEl } from '../../helpers/domStub.js';
import { REVEAL_ITEM_CLASS } from '../../../src/lib/motion.js';

// The selector forms the transcript's mask may ask with: `:scope > *`, then `.c` / `:not(.c)` terms.
const directChildren = (root) => (sel) => {
  const m = /^:scope > \*((?::not\(\.[\w-]+\)|\.[\w-]+)*)$/.exec(sel);
  if (!m) throw new Error(`unmodelled selector ${sel}`);
  const terms = [...m[1].matchAll(/(:not\()?\.([\w-]+)\)?/g)].map(([, not, c]) => [!!not, c]);
  return root.children.filter((el) => terms.every(([not, c]) => el.classList.contains(c) !== not));
};

let rig, section, composer, more, row, dust, assigned = 0;
const savedFetch = globalThis.fetch;

before(async () => {
  rig = installPopupRig();
  globalThis.fetch = async () => { throw new Error('offline'); };
  more = rig.byId('chat-more-btn');
  const dot = rig.byId('chat-status-dot');
  more.children.push(dot);
  let html = '<span id="chat-status-dot"></span>';
  Object.defineProperty(more, 'innerHTML', { get: () => html, set: (v) => { assigned++; html = v; }, configurable: true });
  more.insertAdjacentHTML = (where, h) => { html = where === 'afterbegin' ? h + html : html + h; };
  section = rig.byId('sec-assistant');
  composer = section.querySelector('.chat-composer');
  const transcript = rig.byId('chat-transcript');
  row = stubEl('div', { className: 'msg user' });
  dust = stubEl('div', { className: 'disintegrate-host' });
  transcript.children.push(row, dust);
  transcript.querySelectorAll = directChildren(transcript);
  const { createAssistant } = await import('../../../src/popup/assistant.js');
  const assistant = createAssistant({ getItems: () => [], getTabId: () => 1, getPageUrl: () => 'https://site.example/' });
  assistant.handleToggle(false);
  await new Promise((r) => setTimeout(r, 50));
});
after(async () => { globalThis.fetch = savedFetch; await new Promise((r) => setTimeout(r, 300)); rig.restore(); });

test('the … trigger gains its glyph inserted beside the status dot, never assigned over it', () => {
  assert.equal(assigned, 0);
  assert.equal(more.innerHTML, icon('dots', { size: 16 }) + '<span id="chat-status-dot"></span>');
});

test('the composer carries the drop cue: an icon and its words, hidden from assistive tech', () => {
  const cue = composer.children.find((c) => c.className === 'chat-drop-cue');
  assert.ok(cue);
  assert.equal(cue.getAttribute('aria-hidden'), 'true');
  const [cueIcon, text] = cue.children;
  assert.equal(cueIcon.className, 'chat-drop-cue-icon');
  assert.equal(cueIcon.innerHTML, icon('image', { size: 16 }));
  assert.equal(text.textContent, 'Drop to attach');
});

test('a URL dragged over the composer cues it; the section itself takes no drop', () => {
  const ev = { dataTransfer: { types: ['text/uri-list'] }, preventDefault() {} };
  composer.fire('dragenter', ev);
  assert.ok(composer.classList.contains('drop-over'));
  composer.fire('dragend');
  assert.equal(composer.classList.contains('drop-over'), false);
  assert.equal(section.handlers.drop, undefined);
  assert.equal(section.handlers.dragover, undefined);
});

test('the transcript\'s reveal mask takes its rows, never the dust layers falling over them', () => {
  assert.ok(row.classList.contains(REVEAL_ITEM_CLASS), 'a row is masked at the scroll edges');
  assert.equal(dust.classList.contains(REVEAL_ITEM_CLASS), false, 'a dust layer keeps its own alpha');
  assert.equal(dust.style.getPropertyValue('--dissolve'), '');
});

test('Enter sends the composer\'s text; one that confirms an IME candidate sends nothing', () => {
  const input = rig.byId('chat-input');
  const press = (more = {}) => {
    const ev = { key: 'Enter', shiftKey: false, prevented: false, preventDefault() { ev.prevented = true; }, ...more };
    input.fire('keydown', ev);
    return ev.prevented;
  };
  input.value = 'こんにちは';
  assert.deepEqual([press({ isComposing: true }), input.value], [false, 'こんにちは'], 'the key belongs to the composition');
  assert.deepEqual([press(), input.value], [true, ''], 'the message left the composer');
});
