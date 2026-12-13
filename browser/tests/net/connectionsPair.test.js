// A pairing's connection in the ConnectionManager (contracts/pair §7): its session's to close — a bare
// disconnect, Disconnect all and the saved snapshot all leave it out — and once it ends it leaves no
// trace in the set of URLs the user forgot.
import { test } from 'node:test';
import assert from 'node:assert';
import { ConnectionManager } from '../../js/net/connectionManager.js';
import { makeMockServer, StubWS } from '../helpers/connectionsRig.js';

const PAIR_URL = 'https://abcdefgh12.pair.invalid';
const pairConn = () => ({ url: PAIR_URL, closed: false, close() { this.closed = true; }, onEvent: () => () => {} });

test('a bare disconnect, Disconnect all and the snapshot leave a pairing\'s connection alone', async () => {
  const { fetchImpl } = makeMockServer();
  const mgr = new ConnectionManager({ fetchImpl, WebSocketImpl: StubWS });
  await mgr.connect('http://a:1');
  const pair = pairConn();
  mgr.adopt(pair);
  mgr.disconnect();
  assert.deepEqual(mgr.urls, [PAIR_URL], 'the server went, the pairing stayed');
  await mgr.connect('http://b:2');
  assert.deepEqual(mgr.snapshot().map((s) => s.url), ['http://b:2'], 'never saved');
  mgr.disconnectAll();
  assert.deepEqual(mgr.urls, [PAIR_URL]);
  assert.equal(pair.closed, false);
});

test('a pairing\'s address, disconnected as its session ends, is not remembered as forgotten', () => {
  const mgr = new ConnectionManager({});
  mgr.adopt(pairConn());
  mgr.disconnect(PAIR_URL);
  assert.deepEqual(mgr.urls, []);
  assert.deepEqual(mgr.forgotten, [], 'one entry per pairing would grow without end');
});

test('dialling a pairing\'s address alone is refused, not silently passed; in a batch it is only left out', async () => {
  const { fetchImpl } = makeMockServer();
  const mgr = new ConnectionManager({ fetchImpl, WebSocketImpl: StubWS });
  await assert.rejects(mgr.connect(PAIR_URL), /pairing's address/);
  await mgr.connect([PAIR_URL, 'http://a:1']);
  assert.deepEqual(mgr.urls, ['http://a:1']);
});

test('the console\'s disconnect refuses a pairing\'s address, which only its session closes', async () => {
  const { createConnectApi } = await import('../../js/console/api/connectApi.js');
  const mgr = new ConnectionManager({});
  const pair = pairConn();
  mgr.adopt(pair);
  const { api } = createConnectApi({ app: {}, connMgr: mgr });
  assert.throws(() => api.disconnect(PAIR_URL), /pairing's address/);
  assert.deepEqual([mgr.urls, pair.closed], [[PAIR_URL], false]);
});

test('reconnecting a pairing\'s address is refused before its connection is closed', async () => {
  const mgr = new ConnectionManager({});
  const pair = pairConn();
  mgr.adopt(pair);
  await assert.rejects(mgr.reconnectOne(PAIR_URL), /pairing's address/);
  assert.deepEqual([mgr.urls, pair.closed], [[PAIR_URL], false]);
});
