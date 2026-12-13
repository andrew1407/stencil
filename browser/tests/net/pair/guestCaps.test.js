// What a guest takes from its host (contracts/pair §4), against a raw host it cannot trust: a JSON answer nested
// past caps.maxJsonDepth fails as a malformed one, unfinished answers hold at most caps.maxGuestBytes together
// (the host's own guest aside), and a cancelled request's place comes back only with its FIN.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { loopbackPair } from '../../../js/net/pair/link.js';
import { PairGuest } from '../../../js/net/pair/tunnel.js';
import { Reassembler, encodeFrame } from '../../../js/net/pair/frames.js';
import { chunkMessage, jsonBytes, streamParts } from '../../../js/net/pair/endpoint.js';
import { flush, until } from '../../helpers/timers.js';

const OK = { status: 200, headers: { 'content-type': 'application/json' } };
const bodyOf = (head, body) => {
  const [lead, rest] = streamParts(head, body);
  const out = new Uint8Array(lead.byteLength + rest.byteLength);
  out.set(lead);
  out.set(rest, lead.byteLength);
  return out;
};

// A raw host: it welcomes the hello and hands every request to `answer(m, link)`, which may send anything.
const rawHost = (answer) => {
  const [a, b] = loopbackPair();
  const rx = new Reassembler({ role: 'host' });
  const asked = [];
  a.onMessage((bytes) => {
    const m = rx.push(bytes);
    if (m?.type === 'hello') for (const f of chunkMessage('welcome', 0, jsonBytes({ v: 1, name: 'Host', linkId: 'abcdefgh1234' }), a.maxChunk)) a.send(f);
    if (m?.type === 'request') { asked.push(m); answer(m, a); }
    if (m?.type === 'cancel') asked.push(m);
  });
  return { link: a, guestEnd: b, asked };
};
const respondWith = (link, stream, head, body, fin = true) => link.send(encodeFrame({ type: 'response', stream, fin, payload: bodyOf(head, body) }));
const joined = async (host, opts = {}) => {
  const guest = new PairGuest(host.guestEnd, { name: 'Ann', ...opts });
  await guest.open();
  return { guest, get: (path, init) => guest.fetchImpl(guest.address + path, init) };
};

test('a JSON answer nested past caps.maxJsonDepth fails as a malformed answer; a file\'s raw bytes never count', async () => {
  const deep = new TextEncoder().encode('['.repeat(65) + ']'.repeat(65));
  const host = rawHost((m, link) => respondWith(link, m.stream, OK, deep));
  const { guest, get } = await joined(host);
  await assert.rejects(get('/projects'), /malformed answer/);
  await assert.rejects(get('/projects/p1/files/original', { method: 'POST' }), /malformed answer/, 'a write\'s answer is parsed');
  const file = await get('/projects/p1/files/original');
  assert.equal((await file.arrayBuffer()).byteLength, deep.byteLength, 'a file read is bytes, however they look');
  guest.close();
});

test('unfinished answers past caps.maxGuestBytes together close the guest\'s link bodyTooLarge', async () => {
  const host = rawHost((m, link) => respondWith(link, m.stream, OK, new Uint8Array(600), false));
  const { guest, get } = await joined(host, { caps: { maxGuestBytes: 1000 } });
  let closed = '';
  guest.onClose((code) => { closed = code; });
  const first = get('/projects');
  first.catch(() => {});
  await flush();
  assert.equal(closed, '', 'one answer within the cap waits for its FIN');
  await assert.rejects(get('/projects'), (e) => e.code === 'bodyTooLarge');
  await assert.rejects(first, (e) => e.code === 'bodyTooLarge');
  assert.equal(closed, 'bodyTooLarge');
});

test('the host\'s own guest holds its own responder\'s answers uncapped', async () => {
  const host = rawHost((m, link) => {
    respondWith(link, m.stream, OK, new Uint8Array(600), false);
    queueMicrotask(() => link.send(encodeFrame({ type: 'response', stream: m.stream, fin: true, payload: new TextEncoder().encode('') })));
  });
  const { guest, get } = await joined(host, { own: true, caps: { maxGuestBytes: 1000 } });
  const answers = await Promise.allSettled([get('/a'), get('/b')]);
  assert.deepEqual(answers.map((r) => r.status), ['fulfilled', 'fulfilled']);
  guest.close();
});

test('a cancelled request holds its place until the host\'s FIN: past maxStreams the next one waits for it, then goes', async () => {
  const held = [];
  const host = rawHost((m) => held.push(m.stream));
  const caps = { maxStreams: 2 };
  const { guest, get } = await joined(host, { caps });
  const aborts = [new AbortController(), new AbortController()];
  const cancelled = aborts.map((ac, i) => get(`/c${i}`, { signal: ac.signal }));
  await until(() => held.length === 2, 'both requests reached the host');
  for (const ac of aborts) ac.abort();
  await Promise.allSettled(cancelled);
  const next = get('/next');
  await flush();
  assert.deepEqual(held, [1, 3], 'the third request waits: both places are still held');
  for (const s of [1, 3]) host.link.send(encodeFrame({ type: 'response', stream: s, fin: true }));
  await until(() => held.length === 3, 'the waiting request went');
  assert.deepEqual(held, [1, 3, 5], 'each FIN gave its place back');
  respondWith(host.link, 5, OK, new TextEncoder().encode('{}'));
  assert.equal((await next).status, 200);
  guest.close();
});
