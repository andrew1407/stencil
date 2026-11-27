// The live events feed's socket lifetime: a re-open replaces its socket, never adds one, and the socket it
// replaced closing later reads as no drop (browser/js/net/eventFeed.js).
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { EventFeed } from '../../js/net/eventFeed.js';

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
