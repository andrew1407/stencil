// The assistant settings' Save and Cancel (js/ui/llmSettings/modal.js): Save writes the working copy and closes —
// unless the browser refused to hold the typed session key, when the window stays up on the reason — and Cancel
// writes nothing.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';
import { createMemoryStorage, installMemoryStorage } from '../../helpers/memoryStorage.js';

const local = installMemoryStorage();
const tab = createMemoryStorage();
Object.defineProperty(globalThis, 'sessionStorage', { value: tab, configurable: true, writable: true });
globalThis.fetch = () => Promise.reject(new Error('offline'));
const doc = installDom({ autoCreateById: true }, {
  window: Object.assign(new EventTarget(), { innerWidth: 1280, innerHeight: 800 }),
  matchMedia: () => ({ matches: false }),
  requestAnimationFrame: (fn) => { fn(); return 0; },
  getComputedStyle: () => ({ display: 'block', getPropertyValue: () => '' }),
});
const box = createStubElement('div', { getAnimations: () => [] });
const overlay = doc.register('chat-settings-overlay', createStubElement('div', {
  querySelector: (sel) => (sel.startsWith('#') ? doc.getElementById(sel.slice(1)) : box),
}));

const { setMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');
setMotionPrefs({ mode: 'none' });
const { StencilLlmSettingsModal } = await import('../../../js/ui/llmSettings/modal.js');
const { SESSION_STORAGE_BLOCKED_TEXT } = await import('../../../js/ui/llmSettings/keyRows.js');
const { loadLlmSettings } = await import('../../../js/llm/settings.js');
const { readSessionKey } = await import('../../../js/llm/sessionKey.js');
const { subscribe, EVENTS } = await import('../../../js/eventBus/appBus.js');
StencilLlmSettingsModal.prototype.wire.call(overlay, {});

const $ = (id) => doc.getElementById(id);
const shell = overlay.__stencilModal;
const KEY = 'sk-ant-test-0123456789abcdef';
const openOn = (stored) => {
  local.clear(); tab.clear();
  localStorage.setItem('drawingApp_llmSettings', JSON.stringify(stored));
  if (shell.isOpen()) shell.close();
  shell.open();
};
let saved = 0;
subscribe(EVENTS.llmSettingsChanged, () => { saved += 1; });

test('Save with a session key the browser refuses to hold keeps the window open on the reason', () => {
  openOn({ provider: 'anthropic', model: 'old' });
  $('chat-model').value = ' new-model ';
  $('chat-session-key').value = KEY;
  const { setItem } = tab;
  tab.setItem = () => { throw new Error('QuotaExceededError'); };
  try { $('chat-settings-save').dispatch('click'); } finally { tab.setItem = setItem; }
  assert.equal(shell.isOpen(), true, 'the window stays');
  assert.equal($('chat-session-key-status').textContent, SESSION_STORAGE_BLOCKED_TEXT);
  assert.equal(readSessionKey(), null);
  assert.equal(loadLlmSettings().model, 'new-model', 'the other fields were still saved');
  $('chat-session-key').value = KEY;
  $('chat-settings-save').dispatch('click');
  assert.equal(shell.isOpen(), false, 'once the key is held, Save closes');
  assert.equal(readSessionKey()?.key, KEY);
  assert.ok(!JSON.stringify([...local._map]).includes(KEY), 'and the key never reaches localStorage');
});

test('Save takes text never blurred, announces the change and closes; a stored-key provider asks session storage nothing', () => {
  openOn({ provider: 'openai-compat', baseUrl: 'https://old.example/v1', model: 'old' });
  const before = saved;
  $('chat-base-url').value = ' https://llm.example/v1 ';
  $('chat-model').value = ' gpt-x ';
  $('chat-api-key').value = ' k-1 ';
  $('chat-save-chats').checked = true;
  tab.setItem = () => { throw new Error('refused'); };
  try { $('chat-settings-save').dispatch('click'); } finally { delete tab.setItem; }
  const now = loadLlmSettings();
  assert.deepEqual([now.baseUrl, now.model, now.apiKey, now.saveChats], ['https://llm.example/v1', 'gpt-x', 'k-1', true]);
  assert.equal(saved, before + 1);
  assert.equal(shell.isOpen(), false);
});

test('Cancel closes and writes nothing: the next opening shows what is stored', () => {
  openOn({ provider: 'openai-compat', baseUrl: 'https://old.example/v1', model: 'old' });
  const before = saved;
  $('chat-model').value = 'typed';
  $('chat-model').dispatch('change');
  $('chat-settings-cancel').dispatch('click');
  assert.equal(shell.isOpen(), false);
  assert.equal(loadLlmSettings().model, 'old');
  assert.equal(saved, before);
  shell.open();
  assert.equal($('chat-model').value, 'old', 'the working copy was discarded');
  shell.close();
});
