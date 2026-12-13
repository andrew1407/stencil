// The extension's walkers over the shared LLM wire corpora in common/fixtures/llm/: providerWire (§6 request
// bodies, reply extraction and typed errors) and replyImages (§6.6), through the client the extension ships
// (a byte-pinned port of the browser's). Each family's _schema.md documents its format.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readdirSync, readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import path from 'node:path';

import { createLlmClient, LlmError } from '../../src/llm/client.js';
import { PROVIDER_BASE_URLS } from '../../src/llm/settings.js';

const LLM_FIXTURES = path.join(path.dirname(fileURLToPath(import.meta.url)), '../../..', 'common', 'fixtures', 'llm');

// Every *.json in a family dir is an array of case objects with a unique name.
const loadFamily = (dir) => {
  const files = readdirSync(dir).filter((f) => f.endsWith('.json')).sort();
  assert.ok(files.length > 0, `${dir}: no fixture files`);
  const cases = files.flatMap((file) => JSON.parse(readFileSync(path.join(dir, file), 'utf8')).map((c) => ({ ...c, file })));
  assert.equal(new Set(cases.map((c) => c.name)).size, cases.length, `${dir}: duplicate case names`);
  return cases;
};

// ── providerWire ─────────────────────────────────────────────────────────────
// fixture "provider" → the §5 provider value the client is configured with.
const PROVIDER_MAP = { ollama: 'ollama', openai: 'openai-compat', server: 'stencil-server', anthropic: 'anthropic' };
// An extension page must ask Anthropic for a browser origin (llm-providers.md §6.5).
const DIRECT_BROWSER_ACCESS = 'anthropic-dangerous-direct-browser-access';

// replyImages `payloads`: N bytes, the head's first and zeros after, as base64 wherever the placeholder stands.
const payloadText = ({ head, bytes }) => {
  const buf = Buffer.alloc(bytes);
  Buffer.from(head, 'base64').copy(buf);
  return buf.toString('base64');
};
const withPayloads = (value, texts) => {
  if (typeof value === 'string') return Object.hasOwn(texts, value) ? texts[value] : value;
  if (Array.isArray(value)) return value.map((v) => withPayloads(v, texts));
  if (value && typeof value === 'object') return Object.fromEntries(Object.entries(value).map(([k, v]) => [k, withPayloads(v, texts)]));
  return value;
};
const expand = (fx) => {
  if (!fx.payloads) return fx;
  const texts = Object.fromEntries(Object.entries(fx.payloads).map(([k, p]) => [k, payloadText(p)]));
  return { ...fx, response: withPayloads(fx.response, texts), expectImages: withPayloads(fx.expectImages, texts) };
};

// One family's cases: the request each builds, then the reply, pictures or typed error it extracts.
const walkWire = (family) => async (t) => {
  for (const fx of loadFamily(path.join(LLM_FIXTURES, family)).map(expand)) {
    await t.test(`${fx.file}: ${fx.name}`, async () => {
      assert.ok(PROVIDER_MAP[fx.provider], `unknown provider "${fx.provider}"`);
      const captured = {};
      let requests = 0;
      const fetchImpl = async (url, init) => {
        requests++;
        captured.url = url;
        captured.headers = init.headers || {};
        captured.method = init.method;
        captured.redirect = init.redirect;
        captured.body = JSON.parse(init.body);
        if (fx.errorResponse) {
          const b = fx.errorResponse.body;
          return {
            ok: false,
            status: fx.errorResponse.status,
            // resp.json() rejects on a non-JSON body, exactly like fetch's.
            json: async () => JSON.parse(typeof b === 'string' ? b : JSON.stringify(b)),
          };
        }
        return { ok: true, json: async () => JSON.parse(JSON.stringify(fx.response)) };
      };
      // unsetBaseUrl: the provider's default base URL, as the extension's settings pre-fill it.
      const provider = PROVIDER_MAP[fx.provider];
      const client = createLlmClient({
        settings: { ...fx.settings, provider, ...(fx.unsetBaseUrl ? { baseUrl: PROVIDER_BASE_URLS[provider] } : {}) },
        fetchImpl,
        getToken: () => fx.token ?? '',
      });

      let reply; let error;
      try {
        reply = await client.chatReply({ system: fx.chat.system, messages: fx.chat.messages });
      } catch (err) {
        if (!(err instanceof LlmError)) throw err;
        error = err;
      }

      // The request the builder produced — exact URL, auth, and body; or none at all.
      if (fx.expectNoRequest) {
        assert.equal(requests, 0, 'nothing may be sent');
      } else {
        assert.equal(captured.method, 'POST');
        assert.equal(captured.headers['Content-Type'], 'application/json');
        assert.equal(captured.url, fx.expectUrl);
        assert.equal(captured.headers.Authorization, fx.expectAuthorization);
        for (const [name, value] of Object.entries(fx.expectHeaders || {})) assert.equal(captured.headers[name], value, name);
        assert.equal(captured.headers[DIRECT_BROWSER_ACCESS], fx.provider === 'anthropic' ? 'true' : undefined);
        assert.equal(captured.redirect, 'error', 'no provider\'s 30x carries a key or token onward');
        assert.deepEqual(captured.body, fx.expectBody);
      }

      // The response handling — extracted reply or typed error.
      if (fx.expectError) {
        assert.ok(error, `expected LlmError(${fx.expectError.kind}), got reply ${JSON.stringify(reply)}`);
        assert.equal(error.kind, fx.expectError.kind);
        assert.equal(error.message, fx.expectError.message);
        const key = fx.settings.apiKey ?? '';
        assert.ok(key.length < 8 || !error.message.includes(key), 'the configured key never reaches the error text');
        if ('status' in fx.expectError) assert.equal(error.status, fx.expectError.status);
      } else {
        assert.equal(error, undefined, `unexpected LlmError: ${error?.kind} ${error?.message}`);
        assert.equal(reply.text, fx.expectReply);
        assert.deepEqual(reply.images, fx.expectImages ?? []);
        assert.equal(reply.dropped, fx.expectDropped ?? 0);
      }
    });
  }
};
test('providerWire: request bodies and reply extraction match the golden vectors', walkWire('providerWire'));
test('replyImages: each wire\'s reply pictures are kept, typed and capped (§6.6)', walkWire('replyImages'));
