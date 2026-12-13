// js/worker/projectsWorker.js: the port table behind the tab count and the peer list. A tab that
// said BYE (pagehide) and came back from the bfcache says HELLO again and is counted again; one
// that crashed is dropped once it misses its pings, and the ping timer stops with the last port.
import { test, mock } from 'node:test';
import assert from 'node:assert/strict';
import { MSG } from '../../js/worker/messages.js';

// The SharedWorker global the module installs its onconnect on.
globalThis.self = {};
await import('../../js/worker/projectsWorker.js');

class MockPort {
  constructor() { this.sent = []; this.onmessage = null; }
  start() {}
  postMessage(msg) { this.sent.push(msg); }
  deliver(data) { this.onmessage({ data }); }
  last(type) { return this.sent.filter((m) => m.type === type).at(-1); }
}
// The worker's port table is one for the whole file: each port says BYE as its test ends, pass or fail,
// so a failed test leaves no tab counted in the next.
const connect = (t) => {
  const port = new MockPort();
  globalThis.self.onconnect({ ports: [port] });
  port.deliver({ type: MSG.HELLO });
  t.after(() => port.deliver({ type: MSG.BYE }));
  return port;
};

test('HELLO re-adds a port that said BYE, with the state the tab carries', (t) => {
  const a = connect(t);
  const b = connect(t);
  a.deliver({ type: MSG.ACTIVE, activeId: 'p1' });
  assert.deepEqual(b.last(MSG.TABCOUNT), { type: MSG.TABCOUNT, count: 2, youAreOnly: false });
  a.deliver({ type: MSG.BYE });
  assert.deepEqual(b.last(MSG.TABCOUNT), { type: MSG.TABCOUNT, count: 1, youAreOnly: true });
  assert.deepEqual(b.last(MSG.PEERS).activeIds, []);
  a.deliver({ type: MSG.HELLO, activeId: 'p1', incognito: null });
  assert.deepEqual(b.last(MSG.TABCOUNT), { type: MSG.TABCOUNT, count: 2, youAreOnly: false });
  assert.deepEqual(b.last(MSG.PEERS).activeIds, ['p1']);
  assert.deepEqual(a.last(MSG.TABCOUNT), { type: MSG.TABCOUNT, count: 2, youAreOnly: false });
  // A repeated HELLO from a counted tab neither doubles it nor forgets its project.
  a.deliver({ type: MSG.HELLO });
  assert.equal(b.last(MSG.TABCOUNT).count, 2);
  assert.deepEqual(b.last(MSG.PEERS).activeIds, ['p1']);
});

test('a tab that stops answering pings is dropped; one that answers stays; a thawed one rejoins', (t) => {
  mock.timers.enable({ apis: ['setInterval'] });
  const live = mock.method(globalThis, 'clearInterval');
  try {
    const crashed = connect(t);
    const alive = connect(t);
    crashed.deliver({ type: MSG.ACTIVE, activeId: 'gone' });
    for (let i = 0; i < 4; i++) {
      mock.timers.tick(10_000);
      alive.deliver({ type: MSG.PONG, activeId: null, incognito: null });
    }
    assert.equal(alive.last(MSG.PING).type, MSG.PING);
    assert.deepEqual(alive.last(MSG.TABCOUNT), { type: MSG.TABCOUNT, count: 1, youAreOnly: true });
    assert.deepEqual(alive.last(MSG.PEERS).activeIds, []);
    // A frozen tab's queued pings land on thaw: its PONG brings it back with its state.
    crashed.deliver({ type: MSG.PONG, activeId: 'back', incognito: null });
    assert.equal(alive.last(MSG.TABCOUNT).count, 2);
    assert.deepEqual(alive.last(MSG.PEERS).activeIds, ['back']);
    for (let i = 0; i < 4; i++) {
      mock.timers.tick(10_000);
      alive.deliver({ type: MSG.PONG, activeId: null, incognito: null });
    }
    assert.equal(alive.last(MSG.TABCOUNT).count, 1);
    // Any other word from a port the sweep dropped is answered with a ping, so it PONGs its way back.
    const pings = crashed.sent.length;
    crashed.deliver({ type: MSG.ACTIVE, activeId: 'x' });
    assert.equal(crashed.sent.length, pings + 1);
    assert.equal(crashed.sent.at(-1).type, MSG.PING);
    assert.equal(live.mock.callCount(), 0);
    alive.deliver({ type: MSG.BYE });
    assert.equal(live.mock.callCount(), 1, 'the last port out stops the ping timer');
  } finally {
    live.mock.restore();
    mock.timers.reset();
  }
});

test('a save a closing tab flushes after BYE is relayed, but the tab is never pinged back in', (t) => {
  const closing = connect(t);
  const other = connect(t);
  closing.deliver({ type: MSG.ACTIVE, activeId: 'p1' });
  closing.deliver({ type: MSG.BYE });
  const pings = closing.sent.length;
  closing.deliver({ type: MSG.PROJECTS_CHANGED, id: 'p1' });
  assert.equal(closing.sent.length, pings, 'no ping invites the parted tab back');
  assert.equal(other.last(MSG.PROJECTS_CHANGED).id, 'p1');
  closing.deliver({ type: MSG.PONG, activeId: 'p1', incognito: null });
  assert.deepEqual(other.last(MSG.TABCOUNT), { type: MSG.TABCOUNT, count: 1, youAreOnly: true });
  assert.deepEqual(other.last(MSG.PEERS).activeIds, []);
  // Back from the bfcache, its HELLO still rejoins.
  closing.deliver({ type: MSG.HELLO, activeId: 'p1', incognito: null });
  assert.equal(other.last(MSG.TABCOUNT).count, 2);
});

test('an incognito session is told to the OTHER tabs only, and leaves their lists when it ends or its tab goes', (t) => {
  const a = connect(t);
  const b = connect(t);
  const c = connect(t);
  const session = { name: 'Secret sketch', updatedAt: 5 };
  a.deliver({ type: MSG.INCOGNITO, session });
  assert.deepEqual(a.last(MSG.INCOGNITOS).sessions, [], 'a tab never lists its own');
  assert.deepEqual([b.last(MSG.INCOGNITOS).sessions, c.last(MSG.INCOGNITOS).sessions], [[session], [session]]);
  b.deliver({ type: MSG.INCOGNITO, session: { name: 'Other', updatedAt: 6 } });
  assert.deepEqual(a.last(MSG.INCOGNITOS).sessions, [{ name: 'Other', updatedAt: 6 }]);
  assert.deepEqual(c.last(MSG.INCOGNITOS).sessions.map((s) => s.name), ['Secret sketch', 'Other']);
  a.deliver({ type: MSG.INCOGNITO, session: null });
  assert.deepEqual(c.last(MSG.INCOGNITOS).sessions.map((s) => s.name), ['Other'], 'a cleared session leaves');
  b.deliver({ type: MSG.BYE });
  assert.deepEqual([a.last(MSG.INCOGNITOS).sessions, c.last(MSG.INCOGNITOS).sessions], [[], []], 'a closed tab takes its session with it');
  // A tab that rejoins carries its session back in its HELLO.
  b.deliver({ type: MSG.HELLO, activeId: null, incognito: session });
  assert.deepEqual(a.last(MSG.INCOGNITOS).sessions, [session]);
  assert.deepEqual(b.last(MSG.INCOGNITOS).sessions, []);
});

test('a projects-changed or accent word is relayed to every other tab, never back to its sender', (t) => {
  const a = connect(t);
  const b = connect(t);
  const before = a.sent.length;
  a.deliver({ type: MSG.PROJECTS_CHANGED, id: 'p1', action: 'updated' });
  a.deliver({ type: MSG.ACCENT, accent: 'sky' });
  assert.equal(a.sent.length, before);
  assert.deepEqual(b.last(MSG.PROJECTS_CHANGED), { type: MSG.PROJECTS_CHANGED, id: 'p1', action: 'updated' });
  assert.deepEqual(b.last(MSG.ACCENT), { type: MSG.ACCENT, accent: 'sky' });
});
