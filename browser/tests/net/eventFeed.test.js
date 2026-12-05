// The live events feed's socket lifetime: a re-open replaces its socket, never adds one, and the socket it
// replaced closing later reads as no drop (browser/js/net/eventFeed.js).
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { EventFeed } from '../../js/net/eventFeed.js';
import { Redial, redialDelay, REDIAL_BASE_MS, REDIAL_CAP_MS } from '../../js/net/redial.js';

const sockets = () => {
  const all = [];
  class WS {
    constructor(url) { this.url = url; this.listeners = {}; this.closed = false; all.push(this); }
    addEventListener(type, cb) { (this.listeners[type] ||= []).push(cb); }
    send() {}
    close() { this.closed = true; }
    fire(type, ev = {}) { for (const cb of this.listeners[type] || []) cb(ev); }
  }
  return { WS, all, live: () => all.filter((s) => !s.closed).length };
};

const hooks = (seen) => ({
  url: () => 'ws://h/ws', hello: () => ({ type: 'hello' }), event: () => {},
  lost: () => { seen.lost += 1; }, handshake: () => new Promise(() => {}),
});

test('a second open() closes the socket it replaces: one live socket, not two', () => {
  const { WS, all, live } = sockets();
  const seen = { lost: 0 };
  const feed = new EventFeed(WS, hooks(seen));
  feed.open();
  feed.open();
  assert.equal(all.length, 2);
  assert.equal(live(), 1);
  all[0].fire('close');
  assert.equal(seen.lost, 0, 'the replaced socket closing is no drop of the feed');
  all[1].fire('close');
  assert.equal(seen.lost, 1, 'the current socket closing still is');
  feed.close();
});

test('close() leaves no socket open and tells no drop', () => {
  const { WS, live, all } = sockets();
  const seen = { lost: 0 };
  const feed = new EventFeed(WS, hooks(seen));
  feed.open();
  feed.close();
  all[0].fire('close');
  assert.equal(live(), 0);
  assert.equal(seen.lost, 0);
});

test('a message that is JSON but no object is ignored, and a project event after it still arrives', () => {
  const { WS, all } = sockets();
  const heard = [];
  const feed = new EventFeed(WS, { ...hooks({ lost: 0 }), event: (m) => heard.push(m) });
  feed.open();
  for (const data of ['null', '7', '"x"', '{"type":"project-event","id":1}']) all[0].fire('message', { data });
  assert.deepEqual(heard, [{ type: 'project-event', id: 1 }]);
  feed.close();
});

test('an event that carries its parsed `json` reaches the feed without a parse; a plain one is parsed', () => {
  const { WS, all } = sockets();
  const got = [];
  const feed = new EventFeed(WS, { ...hooks({ lost: 0 }), event: (m) => got.push(m) });
  feed.open();
  const msg = { type: 'project-event', kind: 'updated' };
  all[0].fire('message', { json: msg, get data() { throw new Error('re-serialised'); } });
  all[0].fire('message', { data: JSON.stringify({ type: 'project-event', kind: 'created' }) });
  assert.equal(got[0], msg);
  assert.equal(got[1].kind, 'created');
});

// js/net/redial.js: the delay ladder doubles to its cap, a feed that held a whole cap restarts it,
// and a cancel leaves nothing scheduled.
test('redialDelay doubles from the base and stays at the cap', () => {
  assert.deepEqual([0, 1, 2, 3, 4, 5, 6, 40].map(redialDelay), [1000, 2000, 4000, 8000, 16000, 30000, 30000, 30000]);
  assert.equal(redialDelay(0), REDIAL_BASE_MS);
  assert.equal(redialDelay(99), REDIAL_CAP_MS);
});

test('dropped schedules one run per drop; a feed up for a whole cap restarts the ladder', (t) => {
  t.mock.timers.enable({ apis: ['setTimeout', 'Date'] });
  let runs = 0;
  const r = new Redial(() => { runs++; });
  assert.deepEqual([r.dropped(), r.dropped(), r.dropped()], [1000, 2000, 4000]);
  assert.equal(r.pending, true);
  t.mock.timers.tick(4000);
  assert.equal(runs, 1, 'a later drop replaces the scheduled run');
  r.opened();
  t.mock.timers.tick(REDIAL_CAP_MS - 1);
  assert.equal(r.dropped(), 8000, 'a short-lived feed keeps climbing');
  r.opened();
  t.mock.timers.tick(REDIAL_CAP_MS);
  assert.equal(r.dropped(), 1000);
  assert.equal(runs, 2, 'the 8 s run fired while the feed was up');
  r.cancel();
  assert.equal(r.pending, false);
  t.mock.timers.tick(60_000);
  assert.equal(runs, 2, 'a cancelled retry never runs');
});
