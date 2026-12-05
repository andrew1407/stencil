// The extension's REST client and events feed walked over common/fixtures/server/: each call builds the
// corpus request exactly and hands back the corpus answer whole; the feed takes events, never notices.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { checkSession, connect, createProject, fetchProjectImage, listProjects } from '../../../src/lib/connection/rest.js';
import { subscribeProjectEvents } from '../../../src/lib/connection/events.js';
import { BASE, EXCHANGES, FEED, answerOf, assertPlaced, corpusFetch, stepsOf } from '../../helpers/serverCorpus.js';

const P1 = EXCHANGES.seed[0].record.id;
const P2 = EXCHANGES.seed[1].record.id;
const conn = { url: BASE, token: EXCHANGES.token };
const list = (name) => async (f) =>
  assert.deepEqual(await listProjects({ ...conn }, f), stepsOf(name).flatMap((s) => s.response.json.projects));
const image = (name, id, kind) => async (f) => {
  const blob = await fetchProjectImage({ ...conn }, id, kind, f);
  assert.equal(Buffer.from(await blob.arrayBuffer()).toString('hex'), answerOf(name).bodyHex);
  assert.equal(blob.type, answerOf(name).headers['content-type']);
};

const ops = {
  session: async (f) => {
    assert.deepEqual(await connect(BASE, EXCHANGES.token, f),
      { url: BASE, token: EXCHANGES.token, credential: EXCHANGES.token, credentialKind: '' });
  },
  'session-refused+token-refused': (f) =>
    assert.rejects(connect(BASE, 'tok-wrong', f), (err) => err.status === answerOf('token-refused').status),
  list: list('list'),
  'list-paged': list('list-paged'),
  'create-from-page': async (f) => {
    const { name, source, resource } = stepsOf('create-from-page')[0].request.json;
    assert.deepEqual(await createProject({ ...conn }, { name, source, resource }, f), answerOf('create-from-page').json);
  },
  'file-get': image('file-get', P1, 'original'),
  'file-get-result': image('file-get-result', P1, 'result'),
  'file-get-missing': (f) =>
    assert.rejects(fetchProjectImage({ ...conn }, P2, 'original', f), (err) => err.status === answerOf('file-get-missing').status),
};

const readOnly = 'the extension reads projects and creates them from a page; it never';
const notMade = {
  'token-mint': 'a supplied token mints only after its probe is refused (session-refused)',
  'token-mint-invite': 'the extension mints no invites',
  'list-limit': 'listProjectsIfChanged pages by SHARED_LIST_LIMIT, listProjects by the cursor alone',
  get: `${readOnly} reads a layout`,
  'get-blank': `${readOnly} reads a layout`,
  'get-not-modified': `${readOnly} reads a layout`,
  'get-missing': `${readOnly} reads a layout`,
  create: 'a page image is created without its size',
  'create-from-file': 'a page image is created with its page',
  ...Object.fromEntries(['update', 'update-layout', 'update-conflict', 'update-missing', 'update-name', 'update-color',
    'update-color-clear', 'update-description', 'update-keywords', 'update-expiry', 'update-blank-color',
    'delete', 'delete-missing', 'file-put-original', 'file-put-result', 'file-put-chat', 'file-get-chat',
    'file-delete', 'file-delete-refused'].map((n) => [n, `${readOnly} writes one back`])),
  ...Object.fromEntries(['llm-info', 'llm-chat', 'llm-chat-foreign-prompt', 'llm-off']
    .map((n) => [n, 'the /llm client is common/fixtures/llm/providerWire/server.json'])),
};

test('every exchange case is walked or named as not made', () => assertPlaced(ops, notMade));

for (const [names, run] of Object.entries(ops)) {
  test(`exchange ${names}`, async () => {
    const { fetchImpl, done } = corpusFetch(stepsOf(...names.split('+')));
    await run(fetchImpl);
    done();
  });
}

test('checkSession asks the corpus session probe', async () => {
  const { fetchImpl, done } = corpusFetch(stepsOf('session'));
  await checkSession({ ...conn }, fetchImpl);
  done();
});

test('the feed opens with a corpus hello and hands on events, never notices', () => {
  let ws;
  class WS {
    constructor() { ws = this; this.l = {}; this.sent = []; }
    addEventListener(t, cb) { (this.l[t] ||= []).push(cb); }
    send(data) { this.sent.push(JSON.parse(data)); }
    close() {}
    fire(t, ev = {}) { for (const cb of this.l[t] || []) cb(ev); }
  }
  const seen = [];
  const sub = subscribeProjectEvents({ url: BASE, token: FEED.token }, (m) => seen.push(m), { WebSocket: WS });
  ws.fire('open');
  assert.deepEqual(ws.sent, [FEED.hellos.find((h) => h.name === 'token-only').frame]);
  for (const n of FEED.notices) ws.fire('message', { data: JSON.stringify(n.frame) });
  assert.deepEqual(seen, []);
  for (const e of FEED.events) ws.fire('message', { data: JSON.stringify(e.frame) });
  assert.deepEqual(seen, FEED.events.map((e) => e.frame));
  sub.close();
});
