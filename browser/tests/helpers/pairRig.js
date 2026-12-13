// Shared rig for the pairing suites: the corpora, hex, the corpus matcher ($absent, $string,
// $number, $token), a responder seeded from routes.json, a test link's secret, an empty project
// store and a pair controller over them.
import { readFileSync } from 'node:fs';
import assert from 'node:assert';
import PAIR from '../../../common/config/pair.json' with { type: 'json' };
import { PairHostStore } from '../../js/net/pair/host/store.js';
import { concat } from '../../js/net/pair/frames.js';
import { streamParts } from '../../js/net/pair/endpoint.js';
import { PairController } from '../../js/net/pair/controller.js';
import { ConnectionManager } from '../../js/net/connectionManager.js';
import { FakeRTCPeerConnection } from './fakeRtc.js';

const corpus = (name) => JSON.parse(readFileSync(new URL(`../../../common/fixtures/pair/${name}`, import.meta.url), 'utf8'));
export const FRAMES = corpus('frames.json');
export const CODES = corpus('codes.json');
export const ROUTES = corpus('routes.json');
export const ADDRESSES = corpus('addresses.json');
export const HELLO = corpus('hello.json');

// The secret a test link is admitted with, and an app's project store that holds nothing to share.
export const SECRET = 'AAECAwQFBgcICQoLDA0ODw';
export const STORE = { get: () => null, getMeta: () => null, upsert: () => {}, list: () => [] };

// The app's PairController named `name`, over its own ConnectionManager and STORE, its peer connections made by `Impl`.
export const pairController = (name, Impl = FakeRTCPeerConnection) => new PairController(
  { connections: new ConnectionManager(), activeProjectId: null, storage: { store: STORE } },
  { RTCPeerConnectionImpl: Impl, name: () => name });

export const fromHex = (h) => Uint8Array.from((h.match(/../g) || []).map((b) => parseInt(b, 16)));
export const toHex = (u8) => [...u8].map((b) => b.toString(16).padStart(2, '0')).join('');

export const matches = (actual, expected, where = '$') => {
  if (expected === '$absent') return assert.equal(actual, undefined, `${where} should be absent`);
  if (expected === '$string') return assert.equal(typeof actual, 'string', `${where} should be a string`);
  if (expected === '$number') return assert.equal(typeof actual, 'number', `${where} should be a number`);
  if (expected === '$token') return assert.ok(typeof actual === 'string' && actual.startsWith(PAIR.token.prefix), `${where} should be a token`);
  if (Array.isArray(expected)) {
    assert.ok(Array.isArray(actual), `${where} should be an array`);
    assert.equal(actual.length, expected.length, `${where} length`);
    expected.forEach((e, i) => matches(actual[i], e, `${where}[${i}]`));
    return;
  }
  if (expected && typeof expected === 'object') {
    assert.ok(actual && typeof actual === 'object', `${where} should be an object`);
    for (const [k, v] of Object.entries(expected)) matches(actual[k], v, `${where}.${k}`);
    return;
  }
  assert.deepStrictEqual(actual, expected, where);
};

// `seed` — a case's own, replacing the corpus-wide one; an entry `shared: false` is the host's alone, never shared.
export const seededStore = ({ seed = ROUTES.seed, ...opts } = {}) => {
  const store = new PairHostStore(opts);
  for (const s of seed.filter((e) => e.shared !== false)) {
    const files = Object.fromEntries(Object.entries(s.files).map(([k, f]) => [k, { ext: f.ext, bytes: fromHex(f.bodyHex) }]));
    store.share({ record: s.record, layout: s.layout, files });
  }
  return store;
};

// A routes.json request as the responder takes it, the bearer chosen by `auth`.
export const routeRequest = (req, token) => {
  const headers = { ...(req.headers || {}) };
  const auth = req.auth || 'token';
  if (auth === 'token') headers.authorization = `Bearer ${token}`;
  if (auth === 'wrong') headers.authorization = 'Bearer pt_wrong';
  let body = new Uint8Array(0);
  if (req.json !== undefined) { body = new TextEncoder().encode(JSON.stringify(req.json)); headers['content-type'] = 'application/json'; }
  if (req.bodyHex !== undefined) body = fromHex(req.bodyHex);
  return { method: req.method, path: req.path, query: req.query || '', headers, body };
};

// A stream body joined, as a peer that sends one whole frame of it would: the app never joins one.
export const streamBody = (head, body) => concat(streamParts(head, body));
