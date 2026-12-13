// browser/sw.js run in a vm against a stub Cache Storage: network-first with the cache as the offline
// fallback, a page cached once per path whatever its query, and the runtime cache bounded at
// MAX_ENTRIES with the least recently fetched entries going first and the shell never pruned.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import vm from 'node:vm';
import { stampOf } from '../tools/swStamp.js';

const SRC = readFileSync(new URL('../sw.js', import.meta.url), 'utf8');
const ORIGIN = 'https://app.test';
const MAX = Number(/const MAX_ENTRIES = (\d+);/.exec(SRC)[1]);
const EVERY = Number(/const PRUNE_EVERY = (\d+);/.exec(SRC)[1]);
const urlOf = (k) => (typeof k === 'string' ? k : k.url);

// Insertion-ordered like the real Cache: a put removes the old entry and appends the new one.
const stubCaches = () => {
  const store = new Map();
  const calls = { keys: 0 };
  const cache = {
    put: async (k, res) => { store.delete(urlOf(k)); store.set(urlOf(k), res); },
    match: async (k) => store.get(urlOf(k)),
    keys: async () => { calls.keys++; return [...store.keys()].map((url) => ({ url })); },
    delete: async (k) => store.delete(urlOf(k)),
    add: async (u) => { store.set(new URL(u, `${ORIGIN}/`).href, { body: u }); },
  };
  return { store, calls, caches: { open: async () => cache, keys: async () => ['stencil-v2'], delete: async () => true } };
};

const boot = () => {
  const handlers = {};
  const { store, calls, caches } = stubCaches();
  const net = { down: false, served: [], reply: {} };
  const timers = new Map();
  let nextTimer = 0;
  const ctx = {
    self: { addEventListener: (t, fn) => { handlers[t] = fn; }, location: { origin: ORIGIN, href: `${ORIGIN}/` },
      skipWaiting: () => {}, clients: { claim: () => {} } },
    caches, URL, Promise, Set, Error,
    setTimeout: (fn) => { timers.set(++nextTimer, fn); return nextTimer; },
    clearTimeout: (id) => timers.delete(id),
    fetch: async (req) => {
      if (net.down) throw new TypeError('offline');
      net.served.push(req.url);
      return { ok: true, type: 'basic', body: req.url, clone() { return this; }, ...net.reply };
    },
  };
  vm.runInNewContext(SRC, ctx);
  const get = async (path, mode = 'cors') => {
    let out;
    handlers.fetch({ request: { method: 'GET', url: `${ORIGIN}${path}`, mode },
      respondWith: (p) => { out = p; }, waitUntil: () => {} });
    const res = await out;
    for (let i = 0; i < 4; i++) await new Promise((r) => setImmediate(r));
    return res;
  };
  // Whether the worker answered `request` at all; unanswered, the browser's own fetch takes it.
  const answers = (request) => {
    let answered = false;
    handlers.fetch({ request: { mode: 'cors', ...request }, respondWith: (p) => { answered = true; p.catch(() => {}); }, waitUntil: () => {} });
    return answered;
  };
  const install = async () => {
    let done;
    handlers.install({ waitUntil: (p) => { done = p; } });
    await done;
  };
  const idle = async () => {
    for (const [id, fn] of [...timers]) { timers.delete(id); fn(); }
    for (let i = 0; i < 4; i++) await new Promise((r) => setImmediate(r));
  };
  return { store, calls, net, get, answers, install, idle };
};

test('network first, and the cached copy offline', async () => {
  const sw = boot();
  assert.equal((await sw.get('/js/a.js')).body, `${ORIGIN}/js/a.js`);
  sw.net.down = true;
  assert.equal((await sw.get('/js/a.js')).body, `${ORIGIN}/js/a.js`);
  await assert.rejects(sw.get('/js/never.js'), /offline and not cached/);
});

test('a page is one entry per path: every ?open= link reuses it, online and offline', async () => {
  const sw = boot();
  await sw.get('/index.html?open=p1', 'navigate');
  await sw.get('/index.html?open=p2', 'navigate');
  assert.deepEqual([...sw.store.keys()], [`${ORIGIN}/index.html`]);
  sw.net.down = true;
  assert.ok(await sw.get('/index.html?open=p3', 'navigate'), 'a link never opened before still opens offline');
  assert.equal(sw.store.size, 1);
});

test('a module keeps one entry per URL: a query is its own response', async () => {
  const sw = boot();
  await sw.get('/projects?cursor=a');
  await sw.get('/projects?cursor=b');
  assert.equal(sw.store.size, 2);
});

test('the cache stops at MAX_ENTRIES: the least recently fetched goes first, the shell never', async () => {
  const sw = boot();
  await sw.install();
  const shell = sw.store.size;
  const deployed = stampOf().precache.length;
  assert.ok(shell > 50 && deployed > 600 && MAX >= 1.5 * deployed, `the cap (${MAX}) clears the ${deployed} files a deploy precaches`);
  for (let i = 0; i < MAX - shell; i++) await sw.get(`/js/m${i}.js`);
  await sw.idle();
  await sw.get('/js/m0.js');
  await sw.get('/js/extra.js');
  await sw.idle();
  assert.equal(sw.store.size, MAX);
  assert.ok(!sw.store.has(`${ORIGIN}/js/m1.js`), 'the oldest runtime entry left');
  assert.ok(sw.store.has(`${ORIGIN}/js/m0.js`), 'a re-fetched entry moved to the back');
  assert.ok(sw.store.has(`${ORIGIN}/index.html`) && sw.store.has(`${ORIGIN}/js/index.js`), 'the shell stays');
});

test('a burst of puts prunes once after it, or every PRUNE_EVERY puts, never once per put', async () => {
  const sw = boot();
  for (let i = 0; i < EVERY - 1; i++) await sw.get(`/js/b${i}.js`);
  assert.equal(sw.calls.keys, 0, 'nothing while the burst runs');
  await sw.idle();
  assert.equal(sw.calls.keys, 1, 'one trailing prune');
  for (let i = 0; i < EVERY; i++) await sw.get(`/js/c${i}.js`);
  assert.equal(sw.calls.keys, 2, 'a stream that never pauses still prunes');
  await sw.idle();
  assert.equal(sw.calls.keys, 2, 'and leaves no trailing pass behind');
});

test('a mutation and another origin\'s request are never answered, served or cached by the worker', async () => {
  const sw = boot();
  for (const method of ['POST', 'PUT', 'DELETE', 'PATCH', 'HEAD']) {
    assert.equal(sw.answers({ method, url: `${ORIGIN}/projects/p1` }), false, method);
  }
  for (const url of ['https://other.test/a.png', 'http://app.test/a.png', 'https://app.test:8443/a.png', 'https://app.test.evil.example/a.png']) {
    assert.equal(sw.answers({ method: 'GET', url }), false, url);
  }
  assert.equal(sw.answers({ method: 'GET', url: `${ORIGIN}/a.png` }), true, 'its own origin\'s GET is the one it takes');
  for (let i = 0; i < 4; i++) await new Promise((r) => setImmediate(r));
  assert.deepEqual([sw.net.served, [...sw.store.keys()]], [[`${ORIGIN}/a.png`], [`${ORIGIN}/a.png`]]);
});

test('only a complete same-origin answer is kept: an error, an opaque or a redirected body is passed on uncached', async () => {
  const sw = boot();
  for (const reply of [{ ok: false, status: 404 }, { ok: false, status: 500 }, { type: 'opaque' }, { type: 'cors' }, { type: 'opaqueredirect', ok: false }]) {
    sw.net.reply = reply;
    const res = await sw.get(`/js/${reply.type ?? reply.status}.js`);
    assert.equal(res.type, reply.type ?? 'basic', 'the page still gets the answer');
  }
  assert.equal(sw.store.size, 0);
});
