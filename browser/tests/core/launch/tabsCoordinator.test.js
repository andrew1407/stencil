import { test, beforeEach, afterEach, mock } from 'node:test';
import assert from 'node:assert';
import { MSG } from '../../../js/worker/messages.js';
import { TabsCoordinator } from '../../../js/core/launch/tabsCoordinator.js';

// TabsCoordinator picks the SharedWorker transport when one exists. We stub a
// stub worker + a minimal `window` so construction takes that path in Node, then
// drive incoming worker messages through the captured port to exercise the
// subscribe / emit / unsubscribe registry without any real worker or channel.
class MockPort {
  constructor() { this.sent = []; this.onmessage = null; }
  start() {}
  postMessage(msg) { this.sent.push(msg); }
  deliver(data) { if (this.onmessage) this.onmessage({ data }); }
}

class MockSharedWorker {
  constructor() { this.port = new MockPort(); MockSharedWorker.last = this; }
}

let savedSharedWorker;
let savedWindow;

beforeEach(() => {
  savedSharedWorker = globalThis.SharedWorker;
  savedWindow = globalThis.window;
  globalThis.SharedWorker = MockSharedWorker;
  // #trySharedWorker wires the page lifecycle listeners (kept, to fire them below) and
  // projectsChanged() dispatches a DOM event — best-effort, so a bare window suffices.
  globalThis.window = { listeners: {}, addEventListener(ev, fn) { (this.listeners[ev] ||= []).push(fn); }, dispatchEvent() {} };
});

afterEach(() => {
  if (savedSharedWorker === undefined) delete globalThis.SharedWorker;
  else globalThis.SharedWorker = savedSharedWorker;
  if (savedWindow === undefined) delete globalThis.window;
  else globalThis.window = savedWindow;
});

const port = () => MockSharedWorker.last.port;
const fire = (ev, e = {}) => (globalThis.window.listeners[ev] || []).forEach((fn) => fn(e));

test('uses the SharedWorker transport and says hello', () => {
  new TabsCoordinator();
  assert.deepEqual(port().sent, [{ type: MSG.HELLO }]);
});

test('onTabCount fires with the latest count from a TABCOUNT message', () => {
  const tabs = new TabsCoordinator();
  let got = null;
  tabs.onTabCount(c => { got = c; });
  port().deliver({ type: MSG.TABCOUNT, count: 3, youAreOnly: false });
  assert.deepEqual(got, { count: 3, youAreOnly: false });
});

test('whenReady waits for the roster that follows the count, and carries both', async () => {
  const tabs = new TabsCoordinator();
  let ready = null;
  tabs.whenReady().then((r) => { ready = r; });
  port().deliver({ type: MSG.TABCOUNT, count: 3, youAreOnly: false });
  await Promise.resolve();
  assert.equal(ready, null, 'the count alone does not say which projects the tabs hold');
  port().deliver({ type: MSG.PEERS, activeIds: ['a', 'b'] });
  await Promise.resolve();
  assert.deepEqual(ready, { count: 3, youAreOnly: false, peers: ['a', 'b'] });
});

test('onPeers / onAccent / onIncognitoPeers each receive their own payload', () => {
  const tabs = new TabsCoordinator();
  let peers;
  let accent;
  let incog;
  tabs.onPeers(ids => { peers = ids; });
  tabs.onAccent(key => { accent = key; });
  tabs.onIncognitoPeers(list => { incog = list; });

  port().deliver({ type: MSG.PEERS, activeIds: ['a', 'b'] });
  port().deliver({ type: MSG.ACCENT, key: 'rose' });
  port().deliver({ type: MSG.INCOGNITOS, sessions: [{ name: 'x', updatedAt: 1 }] });

  assert.deepEqual(peers, ['a', 'b']);
  assert.equal(accent, 'rose');
  assert.deepEqual(incog, [{ name: 'x', updatedAt: 1 }]);
});

test('onProjectsChanged receives the full PROJECTS_CHANGED detail', () => {
  const tabs = new TabsCoordinator();
  let detail = null;
  tabs.onProjectsChanged(d => { detail = d; });
  port().deliver({ type: MSG.PROJECTS_CHANGED, action: 'updated', id: 'p1' });
  assert.equal(detail.action, 'updated');
  assert.equal(detail.id, 'p1');
});

test('every subscriber on a channel is notified', () => {
  const tabs = new TabsCoordinator();
  const hits = [];
  tabs.onAccent(() => hits.push('a'));
  tabs.onAccent(() => hits.push('b'));
  port().deliver({ type: MSG.ACCENT, key: 'teal' });
  assert.deepEqual(hits, ['a', 'b']);
});

test('the unsubscribe returned by onX stops further delivery', () => {
  const tabs = new TabsCoordinator();
  let n = 0;
  const off = tabs.onAccent(() => { n++; });
  port().deliver({ type: MSG.ACCENT, key: 'one' });
  off();
  port().deliver({ type: MSG.ACCENT, key: 'two' });
  assert.equal(n, 1);
});

test('a throwing subscriber is isolated so the others still fire', () => {
  const tabs = new TabsCoordinator();
  const hits = [];
  tabs.onTabCount(() => hits.push('first'));
  tabs.onTabCount(() => { throw new Error('boom'); });
  tabs.onTabCount(() => hits.push('third'));
  assert.doesNotThrow(() => port().deliver({ type: MSG.TABCOUNT, count: 1, youAreOnly: true }));
  assert.deepEqual(hits, ['first', 'third']);
});

test('channels are isolated — a PEERS message does not fire tabCount subscribers', () => {
  const tabs = new TabsCoordinator();
  let tabCount = 0;
  let peers = 0;
  tabs.onTabCount(() => { tabCount++; });
  tabs.onPeers(() => { peers++; });
  port().deliver({ type: MSG.PEERS, activeIds: [] });
  assert.equal(peers, 1);
  assert.equal(tabCount, 0);
});

test('outgoing broadcastAccent posts an ACCENT control message to the worker', () => {
  const tabs = new TabsCoordinator();
  port().sent.length = 0; // drop the initial HELLO
  tabs.broadcastAccent('amber');
  assert.deepEqual(port().sent, [{ type: MSG.ACCENT, key: 'amber' }]);
});

test('a worker PING is answered with a PONG carrying the tab\'s state', () => {
  const tabs = new TabsCoordinator();
  tabs.reportActive('p2');
  port().deliver({ type: MSG.PING });
  assert.deepEqual(port().sent.at(-1), { type: MSG.PONG, activeId: 'p2', incognito: null });
});

test('a cancelled unload keeps the tab counted: nothing is said on beforeunload', () => {
  new TabsCoordinator();
  assert.equal(globalThis.window.listeners.beforeunload, undefined);
  fire('beforeunload');
  assert.deepEqual(port().sent, [{ type: MSG.HELLO }]);
});

test('pagehide says BYE; a bfcache restore says HELLO again with the tab\'s state', () => {
  const tabs = new TabsCoordinator();
  tabs.reportActive('p1');
  port().sent.length = 0;
  fire('pagehide');
  assert.deepEqual(port().sent, [{ type: MSG.BYE }]);
  fire('pageshow', { persisted: false });
  assert.equal(port().sent.length, 1, 'a fresh load already said hello in the constructor');
  fire('pageshow', { persisted: true });
  assert.deepEqual(port().sent.at(-1), { type: MSG.HELLO, activeId: 'p1', incognito: null });
});

// The channel transport over a mock channel and mock timers (its ping round is an interval).
class MockChannel { constructor() { this.sent = []; MockChannel.last = this; } postMessage(m) { this.sent.push(m); } }
const onChannel = (fn) => {
  delete globalThis.SharedWorker;
  const savedChannel = globalThis.BroadcastChannel;
  globalThis.BroadcastChannel = MockChannel;
  mock.timers.enable({ apis: ['setInterval', 'setTimeout'] });
  try { fn(); } finally {
    mock.timers.reset();
    if (savedChannel === undefined) delete globalThis.BroadcastChannel; else globalThis.BroadcastChannel = savedChannel;
  }
};

test('the BroadcastChannel roll-call: BYE on pagehide, the roll-call again on a bfcache restore', () => onChannel(() => {
  {
    new TabsCoordinator();
    const sent = MockChannel.last.sent;
    assert.equal(sent[0].type, MSG.HELLO);
    assert.equal(globalThis.window.listeners.beforeunload, undefined);
    fire('pagehide');
    assert.deepEqual(sent.at(-1), { type: MSG.BYE, peerId: sent[0].peerId });
    fire('pageshow', { persisted: true });
    assert.deepEqual(sent.at(-1), sent[0]);
  }
}));

test('on the channel a crashed peer is forgotten after its missed pings; a thawed one comes back', () => onChannel(() => {
  const tabs = new TabsCoordinator();
  let count = null;
  tabs.onTabCount((c) => { count = c.count; });
  const channel = MockChannel.last;
  const hear = (data) => channel.onmessage({ data });
  hear({ type: MSG.HELLO, peerId: 'crashed', activeId: 'p1', incognito: null });
  hear({ type: MSG.HELLO, peerId: 'alive', activeId: null, incognito: null });
  assert.equal(count, 3);
  for (let i = 0; i < 4; i++) {
    mock.timers.tick(10_000);
    hear({ type: MSG.PONG, peerId: 'alive', activeId: null, incognito: null });
  }
  assert.equal(channel.sent.at(-1).type, MSG.PING, 'each round pings the peers');
  assert.equal(count, 2, 'the silent peer left the count; the answering one stayed');
  let peers = null;
  tabs.onPeers((ids) => { peers = ids; });
  hear({ type: MSG.PING, peerId: 'crashed', activeId: 'p1', incognito: null });
  assert.equal(count, 3, 'its queued ping on thaw brings it back');
  assert.deepEqual(peers, ['p1']);
  assert.equal(channel.sent.at(-1).type, MSG.PONG, '…and is answered');
  // A bfcache stay stops the round: no ping goes out while the page is hidden.
  fire('pagehide');
  const sent = channel.sent.length;
  mock.timers.tick(60_000);
  assert.equal(channel.sent.length, sent);
}));
