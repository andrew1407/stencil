// Two PairSessions over a loopback link, each editor's real RemoteSyncController pushing through
// its tunnel: an edit on either side lands on the other, concurrent edits merge through the 409,
// and leave() gives back every connection, link, socket and timer.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { rig, HASH, RECORD } from '../../helpers/coEditRig.js';
import { ConnectionManager } from '../../../js/net/connectionManager.js';
import { loopbackPair } from '../../../js/net/pair/link.js';
import { PairSession } from '../../../js/net/pair/session.js';

const SECRET = 'AAECAwQFBgcICQoLDA0ODw';
const line = (x) => ({ points: [{ x, y: 0 }, { x, y: 1 }], color: '#ff0000' });
const xs = (lines) => lines.map((l) => l.points[0].x).sort();
const until = async (ok, ms = 4000) => {
  const end = Date.now() + ms;
  while (!ok()) { if (Date.now() > end) throw new Error('timed out'); await new Promise((r) => setTimeout(r, 10)); }
};

const ENTRY = {
  record: { ...RECORD, id: 'p1', name: 'Shared', createdAt: 1, updatedAt: 2, version: 0 },
  layout: { lines: [], cropRect: { x: 0, y: 0, w: 4, h: 3 }, rotationQuarters: 0 },
  files: { original: { ext: 'png', bytes: new Uint8Array([1]) } },
};

const pairEditors = async () => {
  const sides = {};
  const manager = (key) => new ConnectionManager({
    onChange: (c) => { if (c.type === 'event') sides[key]?.sync.onServerProjectEvent(c.message, c.connection); },
  });
  const hostConns = manager('host');
  const guestConns = manager('guest');
  const host = new PairSession({ connections: hostConns, name: 'Host' });
  const address = await host.host({ entries: [ENTRY] });
  const [a, b] = loopbackPair();
  host.addGuestLink(a, { access: 'edit', secret: SECRET });
  const guest = new PairSession({ connections: guestConns, name: 'Ann' });
  assert.equal(await guest.join(b, { secret: SECRET }), address);
  const link = { address, remoteId: 'p1', version: 0 };
  sides.host = rig({ conn: hostConns.get(address), link: { ...link } });
  sides.guest = rig({ conn: guestConns.get(address), link: { ...link } });
  for (const s of [sides.host, sides.guest]) { s.app.connections = { get: (u) => (s === sides.host ? hostConns : guestConns).get(u) }; s.sync.noteServerImage({ ...ENTRY.record }); }
  return { host, guest, hostConns, guestConns, sides, address };
};

test('an edit on the host reaches the guest, and an edit on the guest reaches the host', async () => {
  const { host, guest, sides } = await pairEditors();
  assert.equal(host.peers.length, 1);
  assert.equal(guest.peerName, 'Host');
  sides.host.app.lines = [line(1)];
  sides.host.sync.scheduleRemoteSync();
  await until(() => sides.guest.app.lines.length === 1);
  assert.deepEqual(xs(sides.guest.app.lines), [1]);
  sides.guest.app.lines = [...sides.guest.app.lines, line(2)];
  sides.guest.sync.scheduleRemoteSync();
  await until(() => sides.host.app.lines.length === 2);
  assert.deepEqual(xs(sides.host.app.lines), [1, 2]);
  assert.equal(host.store.get('p1').layout.lines.length, 2);
  guest.leave(); host.leave();
});

test('concurrent edits on both sides merge: both lines end up everywhere', async () => {
  const { host, guest, sides } = await pairEditors();
  sides.host.app.lines = [line(5)];
  sides.guest.app.lines = [line(7)];
  sides.host.sync.scheduleRemoteSync();
  sides.guest.sync.scheduleRemoteSync();
  await until(() => xs(sides.host.app.lines).join() === '5,7' && xs(sides.guest.app.lines).join() === '5,7');
  await until(() => host.store.get('p1').layout.lines.length === 2);
  guest.leave(); host.leave();
});

test('leave() gives back every connection and link; the guest sees the host go', async () => {
  const { host, guest, hostConns, guestConns, address } = await pairEditors();
  const ended = [];
  guest.onStatus((s) => ended.push(s.status));
  assert.ok(hostConns.has(address) && guestConns.has(address));
  host.leave();
  await until(() => guest.status === 'ended');
  assert.deepEqual(ended, ['ended']);
  assert.equal(guest.endCode, 'leaving');
  assert.equal(hostConns.urls.length, 0);
  assert.equal(guestConns.urls.length, 0);
  assert.deepEqual(hostConns.snapshot(), []);
});

test('a pairing address is never saved, and connect() refuses to dial one', async () => {
  const { host, guest, guestConns, address } = await pairEditors();
  try {
    assert.deepEqual(guestConns.snapshot(), []);
    await assert.rejects(guestConns.connect(address), /pairing's address/);
    assert.equal(guestConns.urls.length, 1);
  } finally { guest.leave(); host.leave(); }
});

test('Reconnect all and a disconnect naming no url leave the pairing\'s connection to its session', async () => {
  const { host, guest, guestConns, address } = await pairEditors();
  guestConns.disconnect();
  assert.deepEqual(guestConns.urls, [address], 'the newest SERVER would go, never the pair connection');
  await guestConns.reconnect();
  assert.deepEqual(guestConns.urls, [address]);
  assert.equal(guest.status, 'joined');
  assert.equal((await guestConns.get(address).listProjects()).length > 0, true, 'and it still answers');
  guest.leave(); host.leave();
  assert.deepEqual(guestConns.urls, [], 'its own leave is what closes it');
});

test('an Open-in hand-off of a paired project carries the picture inline, never the pair address', async () => {
  const { openInLaunchPayload } = await import('../../../js/core/launch/payload.js');
  const app = { remoteLink: { address: 'https://abcd1234.pair.invalid', remoteId: 'p1', version: 3 }, imageDataUrl: 'data:image/png;base64,AA==',
    imageBaseName: 'map', imageExt: 'png', lines: [], activeProjectId: 'p1', image: {}, canvas: { width: 2, height: 2 }, blankColor: '',
    imageSource: null, imageResource: null };
  const paired = openInLaunchPayload(app);
  assert.equal('server' in paired, false);
  assert.equal(JSON.stringify(paired).includes('pair.invalid'), false);
  app.remoteLink.address = 'https://stencil.example.org';
  assert.equal(openInLaunchPayload(app).server.url, 'https://stencil.example.org', 'a real server still goes by reference');
});

test('a guest with the wrong secret ends the joining session with badSecret', async () => {
  const host = new PairSession({ connections: new ConnectionManager(), name: 'Host' });
  await host.host({ entries: [ENTRY] });
  const [a, b] = loopbackPair();
  host.addGuestLink(a, { access: 'edit', secret: SECRET });
  const guest = new PairSession({ connections: new ConnectionManager(), name: 'Ann' });
  await assert.rejects(guest.join(b, { secret: 'wrong' }), (e) => e.code === 'badSecret');
  assert.equal(guest.status, 'ended');
  assert.equal(guest.endCode, 'badSecret');
  host.leave();
});

test('a whole pairing and leave() leaves no timer, link listener or connection behind', async () => {
  const timers = () => process.getActiveResourcesInfo().filter((r) => r === 'Timeout').length;
  await new Promise((r) => setTimeout(r, 20));
  const before = timers();
  const hostConns = new ConnectionManager();
  const host = new PairSession({ connections: hostConns, name: 'Host' });
  await host.host({ entries: [ENTRY] });
  const [a, b] = loopbackPair();
  host.addGuestLink(a, { access: 'edit', secret: SECRET });
  const guest = new PairSession({ connections: new ConnectionManager(), name: 'Ann' });
  await guest.join(b, { secret: SECRET });
  assert.ok(timers() > before, 'pings run while paired');
  guest.leave();
  host.leave();
  await new Promise((r) => setTimeout(r, 20));
  assert.equal(timers(), before);
  assert.equal(a.listenerCount + b.listenerCount, 0);
  assert.equal(hostConns.urls.length, 0);
});

test('a pairing address makes no share link and offers no invite', async () => {
  const { projectShareLinks } = await import('../../../js/core/launch/shareLinks.js');
  const links = projectShareLinks('http://app/', { name: 'P', serverUrl: 'https://abcd1234.pair.invalid', remoteId: 'p1' });
  assert.deepEqual(links.map((l) => l.kind), ['name']);
  assert.equal(projectShareLinks('http://app/', { serverUrl: 'https://s.example', remoteId: 'p1' })[0].kind, 'server');
});

test('the host removes one guest: that guest ends `removed`, the other and the pairing stay', async () => {
  const host = new PairSession({ connections: new ConnectionManager({}), name: 'Host' });
  await host.host({ entries: [ENTRY] });
  const join = async (name) => {
    const [a, b] = loopbackPair();
    host.addGuestLink(a, { access: 'edit', secret: SECRET });
    const g = new PairSession({ connections: new ConnectionManager({}), name });
    await g.join(b, { secret: SECRET });
    return g;
  };
  const ann = await join('Ann');
  const bob = await join('Bob');
  assert.deepEqual(host.peers.map((p) => p.name), ['Ann', 'Bob']);
  const annId = host.peers[0].id;
  assert.equal(host.removeGuest('nobody'), false);
  assert.equal(host.removeGuest(annId), true);
  await until(() => ann.status === 'ended' && host.peers.length === 1);
  assert.equal(ann.endCode, 'removed');
  assert.equal(host.status, 'hosting');
  assert.equal(bob.status, 'joined');
  assert.deepEqual(host.peers.map((p) => p.name), ['Bob']);
  bob.leave(); host.leave();
});
