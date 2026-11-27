// hello.json (contracts/pair §5) walked by the reference host and guest: each hello, from a raw peer, answered
// with a welcome naming the guest as the host keeps it, or closed with its code (the version first, then refused,
// badSecret, tooManyGuests); each welcome, from a raw host, taken as pinned or closed with its code.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { loopbackPair } from '../../../js/net/pair/link.js';
import { PairHost } from '../../../js/net/pair/host/guests.js';
import { PairHostStore } from '../../../js/net/pair/host/store.js';
import { PairGuest } from '../../../js/net/pair/tunnel.js';
import { decodeFrame } from '../../../js/net/pair/frames.js';
import { chunkMessage, jsonBytes } from '../../../js/net/pair/endpoint.js';
import { HELLO } from '../../helpers/pairRig.js';

const FILL = 'AQEBAQEBAQEBAQEBAQEBAQ';   // the already-welcomed guests' own invite

const answer = (link) => new Promise((resolve) => {
  link.onMessage((bytes) => { if (decodeFrame(bytes).type === 'welcome') resolve({ welcome: true }); });
  link.onClose((code) => resolve({ close: code }));
});

test('hello.json: each hello is welcomed, naming its guest as kept, or closed with its code', async () => {
  for (const c of HELLO.cases) {
    const host = new PairHost(new PairHostStore(), { name: 'Host' });
    for (let i = 0; i < c.guests; i++) {
      const [a, b] = loopbackPair();
      host.addLink(a, { secret: FILL });
      await new PairGuest(b, { name: `G${i}`, clientId: `c${i}`, secret: FILL }).open();
    }
    const [a, b] = loopbackPair();
    const guest = host.addLink(a, { secret: c.secret });
    const got = answer(b);
    for (const f of chunkMessage('hello', 0, jsonBytes(c.hello), b.maxChunk)) b.send(f);
    const r = await got;
    if (c.expect.close) assert.deepEqual(r, { close: c.expect.close }, c.name);
    else { assert.deepEqual(r, { welcome: true }, c.name); assert.equal(guest.name, c.expect.name, c.name); }
    host.close();
  }
});

// A raw host: it waits for the guest's hello, then sends `welcome` (twice when the case says so).
const welcomeFrom = (link, c) => link.onMessage((bytes) => {
  if (decodeFrame(bytes).type !== 'hello') return;
  for (let i = 0; i < (c.twice ? 2 : 1); i++) for (const f of chunkMessage('welcome', 0, jsonBytes(c.welcome), link.maxChunk)) link.send(f);
});

test('hello.json welcomes: a guest takes each welcome as pinned, or closes with its code', async () => {
  for (const c of HELLO.welcomes) {
    const [a, b] = loopbackPair();
    welcomeFrom(a, c);
    const guest = new PairGuest(b, { name: 'Ann', clientId: 'c1', secret: 'AQEBAQEBAQEBAQEBAQEBAQ' });
    let closed = '';
    guest.onClose((code) => { closed = code; });
    const opened = guest.open().catch(() => null);
    await opened;
    await new Promise((r) => setTimeout(r, 5));
    if (c.expect.close) assert.equal(closed, c.expect.close, c.name);
    else {
      assert.equal(closed, '', `${c.name} stays open`);
      assert.deepEqual({ name: guest.welcome.name, linkId: guest.welcome.linkId, access: guest.access }, c.expect, c.name);
    }
    guest.close();
  }
});

test('a link lost while its welcome is sent is reported gone, never joined after it left', async () => {
  const changes = [];
  const host = new PairHost(new PairHostStore(), { name: 'Host', onChange: (c) => changes.push(c.type) });
  const [a, b] = loopbackPair();
  const send = a.send.bind(a);
  a.send = (bytes) => { if (decodeFrame(bytes).type === 'welcome') { a.close('linkLost'); throw new Error('link closed'); } send(bytes); };
  host.addLink(a, { secret: FILL });
  const got = answer(b);
  for (const f of chunkMessage('hello', 0, jsonBytes({ v: 1, name: 'Ann', secret: FILL }), b.maxChunk)) b.send(f);
  await got;
  await new Promise((r) => setTimeout(r, 20));
  assert.deepEqual(changes, ['left']);
  host.close();
});
