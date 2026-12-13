// The pairing corpora walked by the reference implementation: frames.json through frames.js,
// routes.json through the responder over a seeded host store (and the guests' caps' charges),
// addresses.json through urlRules.
import { isStunAddress, isTurnAddress } from '../../../js/net/pair/rtc/stun.js';
import { test } from 'node:test';
import assert from 'node:assert';
import { encodeFrame, decodeFrame, Reassembler, CAPS, jsonOverCaps } from '../../../js/net/pair/frames.js';
import { chunkMessage, streamParts } from '../../../js/net/pair/endpoint.js';
import { respond, viewerMay } from '../../../js/net/pair/host/responder.js';
import { pairAddress, isPairAddress } from '../../../js/core/connection/urlRules.js';
import { FRAMES, ROUTES, ADDRESSES, fromHex, toHex, matches, seededStore, routeRequest, streamBody } from '../../helpers/pairRig.js';

test('frames.json encode: each frame encodes to its hex and decodes back', () => {
  for (const c of FRAMES.encode) {
    const f = { ...c.frame, payload: fromHex(c.frame.payloadHex) };
    assert.equal(toHex(encodeFrame(f)), c.hex, c.name);
    const d = decodeFrame(fromHex(c.hex));
    assert.deepEqual({ type: d.type, stream: d.stream, fin: d.fin, payloadHex: toHex(d.payload) }, c.frame, c.name);
  }
});

test('frames.json decodeErrors: each malformed frame fails with its close code', () => {
  for (const c of FRAMES.decodeErrors) {
    assert.throws(() => decodeFrame(fromHex(c.hex), { ...CAPS, ...c.caps }), (e) => e.code === c.error, c.name);
  }
});

test('frames.json chunk and bodies: messages cut into exactly the pinned frames', () => {
  for (const c of FRAMES.chunk) {
    assert.deepEqual(chunkMessage(c.type, c.stream, fromHex(c.bytesHex), c.maxChunk).map(toHex), c.framesHex, c.name);
  }
  for (const c of FRAMES.bodies) assert.equal(toHex(streamBody(c.headText, fromHex(c.bodyHex))), c.hex, c.name);
});

const shape = (m) => {
  const out = { type: m.type, stream: m.stream };
  if (m.json) out.json = m.json;
  if (m.head) { out.head = m.head; out.bodyHex = toHex(m.body); }
  if (m.dropped) out.dropped = true;
  return out;
};

test('frames.json receive: every sequence yields its messages or closes with its code', () => {
  for (const c of FRAMES.receive) {
    const awaiting = new Set(c.awaiting || []);
    const pictures = new Set(c.pictures || []);
    const wanted = c.access === 'view' ? viewerMay : () => true;
    const bodyCap = (s) => (pictures.has(s) ? { ...CAPS, ...c.caps }.maxChatImageBytes : Infinity);
    const r = new Reassembler({ role: c.role, caps: c.caps, awaiting: (s) => awaiting.has(s), admitted: () => c.admitted !== false, wanted, bodyCap });
    for (const s of c.cancelled || []) r.forget(s);
    const got = [];
    const run = () => { for (const h of c.frames) { const m = r.push(fromHex(h)); if (m) got.push(shape(m)); } };
    if (c.error) { assert.throws(run, (e) => e.code === c.error, c.name); continue; }
    run();
    const order = (a) => (c.expectUnordered ? [...a].sort((x, y) => x.stream - y.stream) : a);
    assert.deepEqual(order(got), order(c.expect), c.name);
  }
});

test('routes.json: every case answers as the server would, events included', async () => {
  for (const c of ROUTES.cases) {
    const store = seededStore({ caps: c.caps, ...(c.seed ? { seed: c.seed } : {}) });
    const events = [];
    store.onEvent((e) => events.push(e));
    const guest = { tokens: new Set(), access: c.access || 'edit' };
    const minted = await respond(store, guest, routeRequest({ method: 'POST', path: '/auth/token', auth: 'none' }));
    const token = JSON.parse(new TextDecoder().decode(minted.body)).token;
    // The walker's chat (§6c): shared from a `chat: true` step on, taking every message, answering none, holding no picture.
    const chat = { on: false, held: 0, shared: () => chat.on, waiting: () => chat.held, waitingOf: () => chat.held, post: () => { chat.held += 1; }, image: () => null };
    for (const [i, step] of c.steps.entries()) {
      const where = `${c.name}#${i}`;
      events.length = 0;
      if (step.unshare) store.unshare(step.unshare);
      else if (step.access) guest.access = step.access;
      else if ('chat' in step) Object.assign(chat, { on: step.chat, held: step.chat ? chat.held : 0 });
      else {
        const res = await respond(store, guest, routeRequest(step.request, token), chat);
        assert.equal(res.status, step.expect.status, `${where} status`);
        for (const [k, v] of Object.entries(step.expect.headers || {})) assert.equal(res.headers[k], v, `${where} header ${k}`);
        if (step.expect.bodyHex !== undefined) assert.equal(toHex(res.body), step.expect.bodyHex, `${where} body`);
        if (step.expect.json) matches(JSON.parse(new TextDecoder().decode(res.body)), step.expect.json, where);
      }
      if (step.events) matches(events, step.events, `${where} events`);
    }
  }
});

test('addresses.json: each link id names its pair address or none, and each URL is one or not', () => {
  for (const c of ADDRESSES.linkIds) {
    if (c.address === null) assert.throws(() => pairAddress(c.linkId), `${c.linkId} names none`);
    else assert.equal(pairAddress(c.linkId), c.address);
  }
  for (const c of ADDRESSES.addresses) assert.equal(isPairAddress(c.url), c.pair, c.url);
});

test('addresses.json stun: a STUN address is stun:host[:port] and nothing else', () => {
  for (const c of ADDRESSES.stun) assert.equal(isStunAddress(c.stun), c.valid, JSON.stringify(c.stun));
});

test('addresses.json turn: a TURN address is turn:host[:port], its login never in it', () => {
  for (const c of ADDRESSES.turn) assert.equal(isTurnAddress(c.turn), c.valid, JSON.stringify(c.turn));
});

test('the guests\' caps charge what guests hold: the host\'s own writes are free, a rewrite and an unshare give back', async () => {
  const store = seededStore({ caps: { maxGuestBytes: 1000 } });
  const own = { own: true, tokens: new Set(['t']) }, peer = { tokens: new Set(['t']) };
  const put = (who, kind, n) => respond(store, who, routeRequest({ method: 'POST', path: `/projects/p2/files/${kind}`, query: 'ext=png', bodyHex: 'ab'.repeat(n) }, 't'));
  assert.equal((await put(own, 'original', 5000)).status, 201, 'the host\'s own editor is never charged');
  assert.equal(store.chargedBytes, 0);
  assert.equal((await put(peer, 'variant1', 800)).status, 201);
  assert.equal((await put(peer, 'variant1', 900)).status, 201, 'a rewrite swaps its own charge');
  assert.equal(store.chargedBytes, 900);
  assert.equal((await put(peer, 'variant2', 200)).status, 507);
  assert.equal(store.deleteFile('p2', 'variant1').error, undefined);
  assert.equal(store.chargedBytes, 0, 'a deleted file gives its bytes back');
  assert.equal((await put(peer, 'variant2', 200)).status, 201);
  store.unshare('p2');
  assert.equal(store.chargedBytes, 0, 'an unshared project gives back everything it held');
});

test('a stream body framed from its pieces is the joined body framed: the same frames, the body never copied whole', () => {
  const body = Uint8Array.from({ length: 50 }, (_, i) => i);
  for (const chunk of [12, 16, 30, 70]) {
    const parts = streamParts({ status: 200, headers: {} }, body);
    assert.equal(parts[1], body, 'the body piece is the caller\'s own bytes');
    assert.deepEqual(chunkMessage('response', 1, parts, chunk).map(toHex), chunkMessage('response', 1, streamBody({ status: 200, headers: {} }, body), chunk).map(toHex), `chunk ${chunk}`);
  }
  assert.deepEqual(chunkMessage('request', 1, [new Uint8Array(0), new Uint8Array(0)], 16).map(toHex), [toHex(encodeFrame({ type: 'request', stream: 1 }))]);
});

test('the depth scan refuses a close with no level open, as it refuses one too many', () => {
  const bytes = (t) => new TextEncoder().encode(t);
  const depth = (maxJsonDepth) => ({ ...CAPS, maxJsonDepth });
  assert.equal(jsonOverCaps(bytes(']]]{{{}}}'), depth(1)), true);
  assert.equal(jsonOverCaps(bytes('{}]{'), depth(64)), true);
  assert.equal(jsonOverCaps(bytes('{"a":"]]"}'), depth(1)), false);
});

test('the same scan counts each `[`, `{` and `,` outside a string against caps.maxJsonValues', () => {
  const bytes = (t) => new TextEncoder().encode(t);
  const values = (maxJsonValues) => ({ ...CAPS, maxJsonValues });
  assert.equal(jsonOverCaps(bytes('{"a":[1,2]}'), values(3)), false, 'two opens and one comma');
  assert.equal(jsonOverCaps(bytes('{"a":[1,2,3]}'), values(3)), true);
  assert.equal(jsonOverCaps(bytes('{"a":"[,,,{"}'), values(1)), false, 'a string\'s characters count none');
});
