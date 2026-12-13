// js/llm/client.js guards: the off switch, the AbortSignal and missing configuration.
// Split from llmClient.test.js.
import { test } from 'node:test';
import assert from 'node:assert';
import { createLlmClient, probeProvider, listModels, LlmError } from '../../js/llm/client.js';
import { makeMockFetch, MSGS } from '../helpers/llmClientRig.js';


test('provider "none": chat throws a typed config error, probe fails offline, no fetch ever fires', async () => {
  const { calls, fetchImpl } = makeMockFetch({ body: {} });
  const client = createLlmClient({ settings: { provider: 'none' }, fetchImpl });
  await assert.rejects(client.chat({ system: 's', messages: MSGS }), (e) => e instanceof LlmError && e.kind === 'config' && /turned off/.test(e.message));
  const probe = await probeProvider({ provider: 'none' }, { fetchImpl });
  assert.deepStrictEqual({ ok: probe.ok, detail: probe.detail }, { ok: false, detail: 'assistant turned off' });
  assert.deepStrictEqual(await listModels({ provider: 'none' }, { fetchImpl }), []);
  assert.strictEqual(calls.length, 0, 'none must never touch the network');
});

test('chat threads an AbortSignal into the fetch; aborting rejects with AbortError', async () => {
  const seen = [];
  const fetchImpl = (url, init) => new Promise((res, reject) => {
    seen.push(init.signal);
    init.signal?.addEventListener('abort', () => reject(new DOMException('Aborted', 'AbortError')));
  });
  const ac = new AbortController();
  const client = createLlmClient({ settings: { provider: 'ollama', baseUrl: 'http://x' }, fetchImpl });
  const p = client.chat({ system: 's', messages: [], signal: ac.signal });
  ac.abort();
  await assert.rejects(p, (e) => e.name === 'AbortError');
  assert.ok(seen[0] instanceof AbortSignal, 'signal reached the fetch init');
});

test('missing configuration and unknown providers throw clearly', async () => {
  const { fetchImpl } = makeMockFetch({});
  await assert.rejects(() => createLlmClient({ settings: { provider: 'ollama', baseUrl: '' }, fetchImpl }).chat({ system: 'S', messages: [] }), /base URL/i);
  await assert.rejects(() => createLlmClient({ settings: { provider: 'stencil-server', serverUrl: '' }, fetchImpl }).chat({ system: 'S', messages: [] }), /server/i);
  await assert.rejects(() => createLlmClient({ settings: { provider: 'weird' }, fetchImpl }).chat({ system: 'S', messages: [] }), /Unknown LLM provider/);
});

// §6.5 on the key path: the host fetch would dial is the one judged, so a name that only looks
// local — a suffix, a userinfo, a prefix — gets no key over plain http.
test('a key rides plain http only to a host that is loopback once the URL is parsed', async () => {
  const KEY = 'sk-ant-test-0123456789abcdef';
  const settings = (baseUrl) => ({ provider: 'anthropic', baseUrl, model: 'm', apiKey: KEY });
  const reply = { status: 200, body: { stop_reason: 'end_turn', content: [{ type: 'text', text: 'ok' }] } };
  for (const baseUrl of ['http://localhost.evil.example', 'http://127.0.0.1.evil.example', 'http://127.0.0.1@evil.example',
    'http://127.0.0.1:1@evil.example:80', 'http://evil-localhost', 'http://0.0.0.0', 'http://10.0.0.1', 'http://[::ffff:127.0.0.1]', 'http://[fe80::1]']) {
    const { calls, fetchImpl } = makeMockFetch(reply);
    await assert.rejects(createLlmClient({ settings: settings(baseUrl), fetchImpl }).chat({ system: 's', messages: MSGS }),
      (e) => e instanceof LlmError && e.kind === 'disabled' && /over plain http/.test(e.message) && !e.message.includes(KEY), baseUrl);
    assert.strictEqual(calls.length, 0, `${baseUrl}: nothing reached the network`);
  }
  for (const baseUrl of ['http://localhost:8787', 'http://LOCALHOST', 'http://app.localhost', 'http://localhost.', 'http://127.0.0.1', 'http://127.8.9.10',
    'http://127.1', 'http://[::1]:8787', 'https://api.example', 'https://10.0.0.1']) {
    const { calls, fetchImpl } = makeMockFetch(reply);
    assert.strictEqual(await createLlmClient({ settings: settings(baseUrl), fetchImpl }).chat({ system: 's', messages: MSGS }), 'ok', baseUrl);
    assert.strictEqual(calls.length, 1, baseUrl);
  }
});
