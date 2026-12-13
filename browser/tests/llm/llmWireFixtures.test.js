// Fixture walker for the LLM conformance corpus in common/fixtures/llm/: providerWire/ and replyImages/ (§6 request
// bodies and reply extraction, client.js), sanitizer/ (provider-error sanitizer vectors) and chatDoc/
// (§12.1 persisted-chat document round-trip and tolerance, store.js). The fixtures are literal JSON and
// other surfaces walk the identical files, so a behaviour change here fails every walker. Self-contained on
// purpose: no tests/helpers imports.
import test from 'node:test';
import assert from 'node:assert/strict';
import { readdirSync, readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';

import { createLlmClient, sanitizeProviderText, LlmError } from '../../js/llm/client.js';
import { withProvider } from '../../js/llm/settings.js';
import { parseChatDoc, buildChatDoc, CHAT_DOC_VERSION } from '../../js/llm/chat/store.js';

const FIXTURES = fileURLToPath(new URL('../../../common/fixtures/llm/', import.meta.url));

// Every *.json in a family dir is an array of case objects with a unique name; read
// once per family however many times a test asks for it.
const families = new Map();
const loadFamily = (family) => {
  if (!families.has(family)) families.set(family, readFamily(family));
  return families.get(family);
};

const readFamily = (family) => {
  const dir = `${FIXTURES}${family}`;
  const files = readdirSync(dir).filter((f) => f.endsWith('.json')).sort();
  assert.ok(files.length > 0, `${family}: no fixture files`);
  const cases = [];
  for (const file of files) {
    const arr = JSON.parse(readFileSync(`${dir}/${file}`, 'utf8'));
    assert.ok(Array.isArray(arr) && arr.length > 0, `${family}/${file}: expected a non-empty array`);
    for (const c of arr) cases.push({ ...c, file });
  }
  const names = new Set();
  for (const c of cases) {
    assert.equal(typeof c.name, 'string');
    assert.ok(!names.has(c.name), `${family}: duplicate case name "${c.name}"`);
    names.add(c.name);
  }
  return cases;
};

// ── providerWire ─────────────────────────────────────────────────────────────
// fixture "provider" → the §5 provider value the client is configured with.
const PROVIDER_MAP = { ollama: 'ollama', openai: 'openai-compat', server: 'stencil-server', anthropic: 'anthropic' };
// A web or extension page must ask Anthropic for a browser origin (llm-providers.md §6.5).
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
  for (const fx of loadFamily(family).map(expand)) {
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
      // unsetBaseUrl: the settings layer fills the provider's default, as the settings form does.
      const settings = fx.unsetBaseUrl
        ? withProvider(fx.settings, PROVIDER_MAP[fx.provider]) : { ...fx.settings, provider: PROVIDER_MAP[fx.provider] };
      const client = createLlmClient({
        settings,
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

// ── sanitizer ────────────────────────────────────────────────────────────────
test('sanitizer: provider-error text vectors match sanitizeProviderText', async (t) => {
  for (const fx of loadFamily('sanitizer')) {
    await t.test(`${fx.file}: ${fx.name}`, () => {
      assert.equal(sanitizeProviderText(fx.input), fx.expect);
    });
  }
});

// The corpus itself must uphold the sanitizer's promise: no fixture expectation
// re-introduces what the sanitizer exists to remove.
test('sanitizer: every expectation is URL-free, token-free and ≤ 200 chars', () => {
  for (const fx of loadFamily('sanitizer')) {
    assert.ok(fx.expect.length <= 200, `${fx.name}: over 200 chars`);
    assert.ok(!/[a-z][a-z0-9+.-]*:\/\//i.test(fx.expect), `${fx.name}: URL survived`);
    assert.ok(!/[A-Za-z0-9_-]{24,}/.test(fx.expect), `${fx.name}: token-shaped run survived`);
    assert.ok(!/[\p{Cc}\p{Cf}]/u.test(fx.expect), `${fx.name}: control/format char survived`);
  }
});

// ── chatDoc ──────────────────────────────────────────────────────────────────
test('chatDoc roundtrip: canonical documents are fixed points of parse/serialize', async (t) => {
  const cases = loadFamily('chatDoc').filter((c) => c.file === 'roundtrip.json');
  assert.ok(cases.length > 0);
  for (const fx of cases) {
    await t.test(fx.name, () => {
      assert.equal(fx.doc.version, CHAT_DOC_VERSION);
      const fromString = parseChatDoc(JSON.stringify(fx.doc));
      assert.deepEqual(fromString, fx.doc, 'parse(JSON string) must equal the document');
      const fromObject = parseChatDoc(JSON.parse(JSON.stringify(fx.doc)));
      assert.deepEqual(fromObject, fx.doc, 'parse(object) must equal the document');
      const rebuilt = buildChatDoc(fromString.messages, fromString.savedAt);
      assert.deepEqual(rebuilt, fx.doc, 'serialize(parse(doc)) must equal the document');
    });
  }
});

test('chatDoc tolerance: lenient-read behavior is pinned', async (t) => {
  const cases = loadFamily('chatDoc').filter((c) => c.file === 'tolerance.json');
  assert.ok(cases.length > 0);
  for (const fx of cases) {
    await t.test(fx.name, () => {
      assert.ok(('doc' in fx) !== ('docString' in fx), 'exactly one of doc/docString');
      const input = 'docString' in fx ? fx.docString : JSON.parse(JSON.stringify(fx.doc));
      const parsed = parseChatDoc(input);
      assert.deepEqual(parsed, fx.expectParsed);
      // A tolerated read must itself be canonical: re-parsing what came out
      // changes nothing (the parser normalizes in one pass).
      if (parsed !== null) assert.deepEqual(parseChatDoc(JSON.stringify(parsed)), parsed);
    });
  }
});
