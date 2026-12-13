// The pairing's toasts (ui/pair/peers.js wireNotices): a guest's join names its access, the host's change
// to it and a failed or dropped link are said, a host's guests coming, changing and going too, and this
// side's own Disconnect says nothing. The session's peer events are proved over a real loopback pairing.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { wireNotices, HOST_TAB } from '../../../js/ui/pair/peers.js';
import { ConnectionManager } from '../../../js/net/connectionManager.js';
import { loopbackPair } from '../../../js/net/pair/link.js';
import { PairSession } from '../../../js/net/pair/session.js';
import { until } from '../../helpers/timers.js';

const IDLE = { role: '', status: 'idle', peerName: '', access: 'edit', endCode: '', peers: [], left: false };
const rig = (tabNames) => {
  const said = [], change = new Set(), peer = new Set();
  const ctl = { state: IDLE, onChange: (cb) => (change.add(cb), () => change.delete(cb)), onPeer: (cb) => (peer.add(cb), () => peer.delete(cb)) };
  const off = wireNotices(ctl, tabNames, (text, kind) => said.push(`${kind}: ${text}`));
  const to = (s) => { ctl.state = { ...ctl.state, ...s }; for (const cb of change) cb(ctl.state); };
  const guest = (e) => { for (const cb of peer) cb(e); };
  return { said, to, guest, off, sizes: () => change.size + peer.size };
};

test('a guest hears its join with its access, each change of it, and why the link dropped', () => {
  const r = rig();
  r.to({ role: 'guest', status: 'joining', peerName: 'Studio' });
  r.to({ status: 'joined', access: 'view' });
  r.to({ access: 'edit' });
  r.to({ access: 'view' });
  r.to({ status: 'ended', endCode: 'removed' });
  assert.deepEqual(r.said, [
    'ok: Joined Studio as a viewer — its projects are read-only here',
    'ok: Studio made you an editor',
    'info: Studio made you a viewer — its projects are read-only here',
    'fail: Disconnected from Studio — the host removed you',
  ]);
});

test('a failed join says whom and why; this side\'s own Disconnect says nothing', () => {
  const r = rig();
  r.to({ role: 'guest', status: 'joining', peerName: 'Studio' });
  r.to({ status: 'ended', endCode: 'refused' });
  r.to({ ...IDLE, peerName: 'Studio' });
  r.to({ role: '', status: 'ended', endCode: 'linkLost' });
  r.to({ ...IDLE, role: 'guest', status: 'joined', peerName: 'Studio' });
  r.to({ status: 'ended', endCode: 'leaving', left: true });
  assert.deepEqual(r.said, [
    'fail: Couldn\'t join Studio — the host said no',
    'fail: Couldn\'t join Studio — the connection dropped',
    'ok: Joined Studio as an editor',
  ]);
});

test('a host that ends the pairing is told as its session ending, its shared projects closed', () => {
  const r = rig();
  r.to({ role: 'guest', status: 'joined', peerName: 'Studio', access: 'edit' });
  r.to({ status: 'ended', endCode: 'leaving' });
  assert.equal(r.said.at(-1), 'info: Studio ended the pairing session — its shared projects were closed here');
});

test('a guest joined by a tab invite names that tab', () => {
  const r = rig(new Map([[HOST_TAB, 'photo.png']]));
  r.to({ role: 'guest', status: 'joined', peerName: 'MacBook', access: 'edit' });
  assert.match(r.said[0], /^ok: Joined .*photo\.png.* as an editor$/);
});

test('a host hears each guest come with its access and code, change, and go, by the name it came under', () => {
  const r = rig();
  r.to({ role: 'host', status: 'hosting', peers: [{ id: 'g2', name: 'Ann', verification: '123456', tabId: '', access: 'view' }] });
  r.guest({ type: 'joined', guest: { id: 'g2', name: 'Ann', access: 'view' } });
  r.guest({ type: 'access', guest: { id: 'g2', name: 'Ann', access: 'edit' } });
  r.guest({ type: 'left', guest: { id: 'g2', name: 'Ann', access: 'edit' }, code: 'removed' });
  r.guest({ type: 'joined', guest: { id: 'g3', name: 'Bo', access: 'edit' } });
  r.guest({ type: 'left', guest: { id: 'g3', name: 'Bo', access: 'edit' }, code: 'idle' });
  r.to({ status: 'ended', endCode: 'linkLost' });
  assert.deepEqual(r.said, [
    'ok: Ann joined as a viewer — code 123456',
    'ok: Ann is now an editor',
    'info: Removed Ann',
    'ok: Bo joined as an editor',
    'info: Bo dropped out — the other side went quiet',
    'fail: Hosting ended — the connection dropped',
  ]);
  r.off();
  assert.equal(r.sizes(), 0, 'its dispose drops both listeners');
});

test('a hosting session tells each guest\'s coming, access and going, never the own nor the whole end', async () => {
  const host = new PairSession({ connections: new ConnectionManager({}), name: 'Host' });
  await host.host({ entries: [] });
  const events = [];
  host.onPeer((e) => events.push(`${e.type}:${e.guest.name}:${e.guest.access}${e.code ? `:${e.code}` : ''}`));
  const join = async (name) => {
    const [a, b] = loopbackPair();
    host.addGuestLink(a, { secret: 'AAECAwQFBgcICQoLDA0ODw', access: 'view' });
    const g = new PairSession({ connections: new ConnectionManager({}), name });
    await g.join(b, { secret: 'AAECAwQFBgcICQoLDA0ODw' });
    return g;
  };
  const ann = await join('Ann');
  await join('Bo');
  const [annId, boId] = host.peers.map((p) => p.id);
  host.setGuestAccess(annId, 'edit');
  host.removeGuest(boId);
  await until(() => events.length === 4, 'the removal is announced');
  host.leave();
  await until(() => ann.status === 'ended', 'the guest hears the host leave');
  assert.deepEqual(events, ['joined:Ann:view', 'joined:Bo:view', 'access:Ann:edit', 'left:Bo:view:removed']);
  assert.equal(ann.status, 'ended');
});

test('the console\'s pair.remove disconnects one guest by its id and says false for any other', async () => {
  const { createPairApi } = await import('../../../js/console/api/pairApi.js');
  const removed = [];
  const app = { pairing: { removeGuest: (id) => { removed.push(id); return id === 'g2'; } } };
  const { pair } = createPairApi({ app, guard: (o) => o }).api;
  assert.equal(pair.remove('g2'), true);
  assert.equal(pair.remove(7), false);
  assert.deepEqual(removed, ['g2', '7'], 'the id goes as a string, as peers name it');
});

test('a host hears a guest remove a shared project\'s file, by what the file is and the project\'s name', async () => {
  const r = rig();
  r.to({ role: 'host', status: 'hosting', peers: [{ id: 'g2', name: 'Ann', tabId: '', access: 'edit' }] });
  for (const [kind, words] of [['variant3', 'variant 3'], ['video', 'the video'], ['chat', 'the saved chat']])
    r.guest({ type: 'fileRemoved', guest: { id: 'g2', name: 'Ann', access: 'edit' }, projectId: 'p1', kind, project: 'Shared' });
  r.guest({ type: 'fileRemoved', guest: { id: 'g2', name: 'Ann', access: 'edit' }, projectId: 'p1', kind: 'variant1', project: '' });
  assert.deepEqual(r.said, ['info: Ann removed variant 3 of “Shared”', 'info: Ann removed the video of “Shared”',
    'info: Ann removed the saved chat of “Shared”', 'info: Ann removed variant 1 of “a shared project”']);
});

test('a guest deleting a shared file over the pairing reaches the host as a fileRemoved peer event', async () => {
  const host = new PairSession({ connections: new ConnectionManager({}), name: 'Host' });
  const files = { variant2: { bytes: new Uint8Array([1]), ext: 'png' } };
  await host.host({ entries: [{ record: { id: 'p1', name: 'Shared' }, layout: null, files }] });
  const events = [];
  host.onPeer((e) => { if (e.type === 'fileRemoved') events.push(`${e.guest.name}:${e.projectId}:${e.kind}:${e.project}`); });
  const [a, b] = loopbackPair();
  host.addGuestLink(a, { secret: 'AAECAwQFBgcICQoLDA0ODw', access: 'edit' });
  const connections = new ConnectionManager({});
  const ann = new PairSession({ connections, name: 'Ann' });
  const address = await ann.join(b, { secret: 'AAECAwQFBgcICQoLDA0ODw' });
  await connections.get(address).deleteFile('p1', 'variant2');
  await connections.get(address).deleteFile('p1', 'variant2');
  assert.deepEqual(events, ['Ann:p1:variant2:Shared'], 'once: a file already gone is no removal');
  ann.leave();
  host.leave();
});
