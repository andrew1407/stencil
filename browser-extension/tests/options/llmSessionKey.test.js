// options/llm.js loaded in the options-page rig with anthropic saved: the session-key rows it
// adds, a typed key going to chrome.storage.session alone on Save, the expiry line, and Forget.
import { test, before, after } from 'node:test';
import assert from 'node:assert/strict';
import { installPopupRig } from '../helpers/popupRig.js';
import { LLM_SETTINGS_KEY } from '../../src/llm/settings.js';
import { SESSION_KEY_ITEM } from '../../src/llm/sessionKey.js';

const KEY = 'sk-ant-test-0123456789abcdef';
const SAVED = { provider: 'anthropic', baseUrl: 'https://api.anthropic.test', model: 'm', apiKey: '', serverUrl: '', serverToken: '', shareTabs: false };
let rig, realFetch;
const settle = async () => { for (let i = 0; i < 12; i++) await new Promise((r) => setImmediate(r)); };
const el = (id) => rig.byId(id);

before(async () => {
  rig = installPopupRig({ page: 'src/options/options.html', local: { [LLM_SETTINGS_KEY]: SAVED } });
  realFetch = globalThis.fetch;
  globalThis.fetch = async () => { throw new Error('offline'); };
  await import('../../src/options/llm.js');
  await settle();
});
after(() => { globalThis.fetch = realFetch; rig.restore(); });

test('the rows close the endpoint block: a password field nothing fills back, shown for anthropic only', async () => {
  const rows = el('llm-base-rows').innerHTML;
  assert.match(rows, /<input id="llm-sessionkey" type="password" autocomplete="off"/);
  assert.ok(rows.trimEnd().endsWith('</div>') && rows.indexOf('llm-session-rows') >= 0);
  assert.equal(el('llm-session-rows').hidden, false);
  assert.equal(el('llm-sessionkey').value, '');
  assert.equal(el('llm-sessionkey-status').textContent, 'No key for this session.');
  assert.equal(el('llm-sessionkey-forget').disabled, true);
  el('llm-provider').value = 'openai-compat';
  el('llm-provider').fire('change', {});
  assert.equal(el('llm-session-rows').hidden, true);
  el('llm-provider').value = 'anthropic';
  el('llm-provider').fire('change', {});
  assert.equal(el('llm-session-rows').hidden, false);
  await settle();
});

test('Save holds a typed key for the session only, empties the field and names the expiry', async () => {
  el('llm-sessionkey').value = `  ${KEY} `;
  el('llm-save').fire('click', {});
  await settle();
  assert.equal(rig.chrome.peekSession()[SESSION_KEY_ITEM].key, KEY);
  assert.ok(!JSON.stringify(rig.chrome.peek()).includes(KEY), 'storage.local never saw the key');
  assert.equal(el('llm-sessionkey').value, '', 'the field is never filled back');
  assert.match(el('llm-sessionkey-status').textContent, /^Key kept for this browser session until .+\.$/);
  assert.ok(!el('llm-sessionkey-status').textContent.includes(KEY));
  assert.equal(el('llm-sessionkey-forget').disabled, false);
});

test('Forget drops the held key and says so', async () => {
  el('llm-sessionkey-forget').fire('click', {});
  await settle();
  assert.equal(rig.chrome.peekSession()[SESSION_KEY_ITEM], undefined);
  assert.equal(el('llm-sessionkey-status').textContent, 'No key for this session.');
  assert.equal(el('llm-sessionkey-forget').disabled, true);
});
