// browser/js/net/serverConnection.js walked over common/fixtures/server/: each call builds the corpus
// request exactly and hands back the corpus answer whole; the feed sends a corpus hello and takes
// its events, never its notices.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { ServerConnection } from '../../js/net/serverConnection.js';
import { REMOTE_FLAG } from '../../js/core/connection/urlRules.js';
import { readUploadReply } from '../../js/net/remoteSync.js';
import { StubWS } from '../helpers/connectionsRig.js';
import { BASE, EXCHANGES, FEED, answerOf, assertPlaced, corpusFetch, rejectsWith, stepsOf } from '../helpers/serverCorpus.js';

const P1 = EXCHANGES.seed[0].record.id;
const P2 = EXCHANGES.seed[1].record.id;
const MISSING = 'p_gone9_z';
const requestOf = (name) => stepsOf(name)[0].request;
const untag = ({ [REMOTE_FLAG]: flag, serverUrl, ...rec }) => (assert.equal(flag, true), assert.equal(serverUrl, BASE), rec);
const hexOf = async (blob) => Buffer.from(await blob.arrayBuffer()).toString('hex');

const update = (name) => async (c) => {
  const r = requestOf(name);
  assert.deepEqual(untag(await c.updateProject(r.path.split('/').pop(), r.json)), answerOf(name).json);
};
const fileGet = (name) => async (c) => {
  const r = requestOf(name);
  const [, , id, , kind] = r.path.split('/');
  const blob = await c.fetchFile(id, kind);
  assert.equal(await hexOf(blob), answerOf(name).bodyHex);
  assert.equal(blob.type, answerOf(name).headers['content-type']);
};
const filePut = (name) => async (c) => {
  const r = requestOf(name);
  const [, , id, , kind] = r.path.split('/');
  const opts = { ext: r.query.ext, w: Number(r.query.w), h: Number(r.query.h) };
  const reply = await c.putFile(id, kind, Buffer.from(r.bodyHex, 'hex'), opts);
  assert.deepEqual(await readUploadReply(reply), answerOf(name).json);
};
const list = (name) => async (c) => {
  const pages = stepsOf(name).flatMap((s) => s.response.json.projects);
  assert.deepEqual((await c.listProjects()).map(untag), pages);
};

const ops = {
  'token-mint+session': async (c) => {
    c.credentialKind = 'admin';
    c.token = EXCHANGES.admin;
    await c.handshake();
    assert.equal(c.token, answerOf('token-mint').json.token);
    assert.equal(c.status, 'connected');
  },
  'token-mint-invite': async (c) => {
    c.credential = EXCHANGES.admin;
    assert.equal(await c.mintInvite(), `${BASE}#token=${answerOf('token-mint-invite').json.token}`);
  },
  'session-refused+token-refused': async (c) => {
    c.token = c.credential = 'tok-wrong';
    await assert.rejects(c.handshake(), (err) => err.expired === true && err.status === 401);
    assert.equal(c.status, 'expired');
  },
  session: async (c) => { await c.handshake(); assert.equal(c.status, 'connected'); },
  list: list('list'),
  'list-paged': list('list-paged'),
  get: async (c) => assert.deepEqual(await c.getProject(P1), answerOf('get').json),
  'get-blank': async (c) => assert.deepEqual(await c.getProject(P2), answerOf('get-blank').json),
  'get-missing': (c) => rejectsWith(c.getProject(MISSING), 'get-missing'),
  create: async (c) => assert.deepEqual(untag(await c.createProject(requestOf('create').json)), answerOf('create').json),
  'create-from-page': async (c) =>
    assert.deepEqual(untag(await c.createProject(requestOf('create-from-page').json)), answerOf('create-from-page').json),
  'create-from-file': async (c) =>
    assert.deepEqual(untag(await c.createProject(requestOf('create-from-file').json)), answerOf('create-from-file').json),
  update: update('update'),
  'update-layout': update('update-layout'),
  'update-name': update('update-name'),
  'update-color': update('update-color'),
  'update-color-clear': update('update-color-clear'),
  'update-description': update('update-description'),
  'update-keywords': update('update-keywords'),
  'update-expiry': update('update-expiry'),
  'update-blank-color': update('update-blank-color'),
  'update-conflict': (c) => rejectsWith(c.updateProject(P1, requestOf('update-conflict').json), 'update-conflict'),
  'update-missing': (c) => rejectsWith(c.updateProject(MISSING, requestOf('update-missing').json), 'update-missing'),
  delete: async (c) => assert.equal(await c.deleteProject(P1), null),
  'delete-missing': async (c) => assert.equal(await c.deleteProject(MISSING), null),
  'file-get': fileGet('file-get'),
  'file-get-result': fileGet('file-get-result'),
  'file-get-chat': fileGet('file-get-chat'),
  'file-get-missing': (c) => rejectsWith(c.fetchFile(P2, 'original'), 'file-get-missing'),
  'file-put-original': filePut('file-put-original'),
  'file-put-result': filePut('file-put-result'),
  'file-put-chat': filePut('file-put-chat'),
  'file-delete': async (c) => assert.equal(await c.deleteFile(P1, 'chat'), null),
  'file-delete-refused': (c) => rejectsWith(c.deleteFile(P1, 'original'), 'file-delete-refused'),
};

const notMade = {
  'list-limit': 'every list walks the cursor without ?limit=',
  'get-not-modified': 'a project read never revalidates',
  'llm-info': 'the /llm client is common/fixtures/llm/providerWire/server.json',
  'llm-chat': 'the /llm client is common/fixtures/llm/providerWire/server.json',
  'llm-chat-foreign-prompt': 'the /llm client is common/fixtures/llm/providerWire/server.json',
  'llm-off': 'the /llm client is common/fixtures/llm/providerWire/server.json',
};

test('every exchange case is walked or named as not made', () => assertPlaced(ops, notMade));

for (const [names, run] of Object.entries(ops)) {
  test(`exchange ${names}`, async () => {
    const { fetchImpl, done } = corpusFetch(stepsOf(...names.split('+')));
    const conn = new ServerConnection(BASE, { token: EXCHANGES.token, fetchImpl, WebSocketImpl: StubWS, clientId: 'c_walker' });
    await run(conn);
    done();
    conn.close();
  });
}

test('the feed opens with a corpus hello and hands on events, never notices', async () => {
  const { fetchImpl } = corpusFetch(stepsOf('session'));
  const conn = new ServerConnection(BASE, { token: FEED.token, fetchImpl, WebSocketImpl: StubWS, clientId: 'c_walker' });
  const sent = [];
  const seen = [];
  conn.onEvent((msg) => seen.push(msg));
  await conn.handshake();
  StubWS.last.send = (data) => sent.push(JSON.parse(data));
  StubWS.last.fire('open');
  assert.deepEqual(sent, [FEED.hellos.find((h) => h.name === 'with-client-id').frame]);
  for (const n of FEED.notices) StubWS.last.fire('message', { data: JSON.stringify(n.frame) });
  assert.deepEqual(seen, []);
  for (const e of FEED.events) StubWS.last.fire('message', { data: JSON.stringify(e.frame) });
  assert.deepEqual(seen, FEED.events.map((e) => e.frame));
  conn.close();
});
