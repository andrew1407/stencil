// Mid-session re-mint (js/net/connectionManager.js, extension parity with connections.js
// req()): one retry with the credential, the kind it records, and the remote listing tags.
import { test } from 'node:test';
import assert from 'node:assert';
import { ServerConnection } from '../../js/net/serverConnection.js';
import { REMOTE_FLAG } from '../../js/core/connection/urlRules.js';
import { makeMockServer, StubWS } from '../helpers/connectionsRig.js';
import { ConnectionManager } from '../../js/net/connectionManager.js';

// ── Mid-session re-mint (extension parity: connections.js req()) ────────────
test('a mid-session 401 re-mints with the credential and retries exactly once', async () => {
  const opts = { requireToken: 'issued-token', adminToken: 'adm' };
  const { state, fetchImpl } = makeMockServer(opts);
  const c = new ServerConnection('http://a:1', { token: 'adm', fetchImpl, WebSocketImpl: StubWS });
  await c.handshake();
  assert.equal(c.token, 'issued-token');

  // The server restarts: it forgets the session and mints a NEW token now.
  state.requireToken = 'issued-token-2';
  opts.mintToken = 'issued-token-2';
  state.calls.length = 0;
  const list = await c.listProjects(); // 401 → re-mint with 'adm' → retry, in place
  assert.deepEqual(state.calls, ['GET /projects', 'POST /auth/token', 'GET /projects']);
  assert.ok(Array.isArray(list));
  assert.equal(c.token, 'issued-token-2', 'the freshly minted session is adopted');
  assert.equal(c.credential, 'adm', 'the credential itself is never replaced');
  assert.equal(c.status, 'connected', 'a rescued session never surfaces as expired');
});

test('the mid-session re-mint happens once only: a dead credential lands expired', async () => {
  const opts = { requireToken: 'issued-token', adminToken: 'adm' };
  const { state, fetchImpl } = makeMockServer(opts);
  const c = new ServerConnection('http://a:1', { token: 'adm', fetchImpl, WebSocketImpl: StubWS });
  await c.handshake();

  // The server restarts AND rotates its admin token: nothing we hold works.
  state.requireToken = 'issued-token-2';
  opts.adminToken = 'other-admin';
  state.calls.length = 0;
  const err = await c.listProjects().then(() => null, (e) => e);
  assert.match(err.message, /bad admin token/);
  assert.equal(err.expired, true, 'flagged for the UI: only a new token helps');
  // Exactly one re-mint attempt, and /auth/token's own 401 never re-mints again.
  assert.deepEqual(state.calls, ['GET /projects', 'POST /auth/token']);
  assert.equal(c.status, 'expired');
});

test('a session minted with no credential (an open server) re-mints the same way after its TTL', async () => {
  const opts = {};
  const { state, fetchImpl } = makeMockServer(opts);
  const c = new ServerConnection('http://a:1', { fetchImpl, WebSocketImpl: StubWS });
  await c.handshake(); // open server: mints anonymously, credential stays ''
  state.requireToken = 'issued-token-2';
  opts.mintToken = 'issued-token-2';
  state.calls.length = 0;
  await c.listProjects();
  assert.deepEqual(state.calls, ['GET /projects', 'POST /auth/token', 'GET /projects']);
  assert.equal(c.token, 'issued-token-2');
  assert.equal(c.credential, '', 'still no credential to save');
});

test('a pasted token never re-mints anonymously: only its own credential mints', async () => {
  const { state, fetchImpl } = makeMockServer({ requireToken: 'sess1', adminToken: 'adm' });
  const c = new ServerConnection('http://a:1', { token: 'sess1', fetchImpl, WebSocketImpl: StubWS });
  await c.handshake();
  state.requireToken = 'other';
  state.calls.length = 0;
  const err = await c.listProjects().then(() => null, (e) => e);
  assert.equal(err.expired, true);
  assert.deepEqual(state.calls, ['GET /projects', 'POST /auth/token']);
});

test('the handshake proves a token with GET /auth/session, and one project on a server without it', async () => {
  const modern = makeMockServer({ requireToken: 't' });
  await new ServerConnection('http://a:1', { token: 't', fetchImpl: modern.fetchImpl, WebSocketImpl: StubWS }).handshake();
  assert.deepEqual(modern.state.calls, ['GET /auth/session'], 'never a full listing');
  const old = makeMockServer({ requireToken: 't', noSessionRoute: true });
  const seen = [];
  const fetchImpl = (url, init) => { seen.push(url); return old.fetchImpl(url, init); };
  await new ServerConnection('http://a:1', { token: 't', fetchImpl, WebSocketImpl: StubWS }).handshake();
  assert.deepEqual(seen, ['http://a:1/auth/session', 'http://a:1/projects?limit=1']);
});

test('a successful mid-session rescue records the credential kind, like handshake()', async () => {
  // The pasted credential probed fine at connect (kind unknown); after it re-mints a
  // working session mid-flight, the kind is recorded so the next connect skips the probe.
  const opts = { requireToken: 'sess1' };
  const { state, fetchImpl } = makeMockServer(opts);
  const c = new ServerConnection('http://a:1', { token: 'sess1', fetchImpl, WebSocketImpl: StubWS });
  await c.handshake();
  assert.equal(c.credentialKind, '');
  state.requireToken = 'issued-token-2';
  opts.mintToken = 'issued-token-2';
  await c.listProjects();
  assert.equal(c.credentialKind, 'admin');
});

test('listProjects tags every record remote with its serverUrl', async () => {
  const { fetchImpl } = makeMockServer({ projects: [{ id: 'p_a_b', name: 'X', version: 1 }] });
  const c = new ServerConnection('http://srv:9', { token: 't', fetchImpl, WebSocketImpl: StubWS });
  await c.handshake();
  const list = await c.listProjects();
  assert.equal(list.length, 1);
  assert.equal(list[0][REMOTE_FLAG], true);
  assert.equal(list[0].serverUrl, 'http://srv:9');
});

test('a 30x from the server is refused, never followed with the bearer', async () => {
  const seen = [];
  const fetchImpl = async (url, init) => {
    seen.push({ url, redirect: init.redirect });
    return { ok: false, status: 0, type: 'opaqueredirect', json: async () => ({}) };
  };
  const c = new ServerConnection('http://a:1', { token: 'tok', fetchImpl, WebSocketImpl: StubWS });
  const err = await c.listProjects().then(() => null, (e) => e);
  assert.match(err.message, /redirected/);
  assert.deepEqual(seen, [{ url: 'http://a:1/projects', redirect: 'manual' }]);
});

// A session-only credential (`saved`): a link's differing token connects for this session, the persisted
// snapshot keeps the saved one, and a refusal of the link's token never marks the saved one expired.
test('the live connection uses the link\'s token; the snapshot keeps the saved credential and its kind', async () => {
  const { fetchImpl } = makeMockServer();
  const mgr = new ConnectionManager({ fetchImpl, WebSocketImpl: StubWS });
  await mgr.connect({ url: 'http://a:1', token: 'link-token', saved: { token: 'saved-admin', kind: 'admin' } });
  assert.strictEqual(mgr.get('http://a:1').credential, 'link-token');
  assert.deepStrictEqual(mgr.snapshot(), [{ url: 'http://a:1', token: 'saved-admin', kind: 'admin' }]);
});

test('a refused session-only token leaves the saved credential\'s expired row as it was', async () => {
  const { fetchImpl } = makeMockServer({ requireToken: 'good', adminToken: 'adm' });
  const mgr = new ConnectionManager({ fetchImpl, WebSocketImpl: StubWS });
  mgr.adoptExpired({ url: 'http://a:1', token: 'saved-old' });
  await assert.rejects(() => mgr.connect({ url: 'http://a:1', token: 'bad', saved: { token: 'saved-old' } }));
  assert.deepStrictEqual(mgr.snapshot(), [{ url: 'http://a:1', token: 'saved-old', expired: true }]);
});
