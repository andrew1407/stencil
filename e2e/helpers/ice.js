// The pairing specs' own ICE servers, on loopback so nothing off this machine reaches them (a browser's
// interface-bound sockets still get their replies): a STUN responder (RFC 5389 Binding) and a TURN one
// (RFC 8656 over UDP, long-term credentials) that relays nothing, since a spec needs only the candidate.
// Each counts what it was asked.
import dgram from 'node:dgram';
import crypto from 'node:crypto';

const MAGIC = 0x2112a442;
const HOST = '127.0.0.1';

export const startStun = async () => {
  const sock = dgram.createSocket('udp4');
  const stun = { asked: 0, url: '', close: () => sock.close() };
  sock.on('message', (msg, from) => {
    if (msg.length < 20 || msg.readUInt16BE(0) !== 0x0001 || msg.readUInt32BE(4) !== MAGIC) return;
    stun.asked += 1;
    const res = Buffer.alloc(32);
    res.writeUInt16BE(0x0101, 0); res.writeUInt16BE(12, 2); msg.copy(res, 4, 4, 20);
    res.writeUInt16BE(0x0020, 20); res.writeUInt16BE(8, 22); res.writeUInt8(1, 25);
    res.writeUInt16BE(from.port ^ (MAGIC >>> 16), 26);
    const ip = from.address.split('.').reduce((n, o) => (n << 8) | Number(o), 0);
    res.writeUInt32BE((ip ^ MAGIC) >>> 0, 28);
    sock.send(res, from.port, from.address);
  });
  await new Promise((r) => sock.bind(0, HOST, r));
  stun.url = `stun:${HOST}:${sock.address().port}`;
  return stun;
};

const REALM = 'stencil.test';
const A = { USERNAME: 0x0006, INTEGRITY: 0x0008, ERROR: 0x0009, LIFETIME: 0x000d, REALM: 0x0014, NONCE: 0x0015, RELAYED: 0x0016, MAPPED: 0x0020 };

const attr = (type, value) => {
  const pad = Buffer.alloc((4 - (value.length % 4)) % 4);
  const head = Buffer.alloc(4);
  head.writeUInt16BE(type, 0); head.writeUInt16BE(value.length, 2);
  return Buffer.concat([head, value, pad]);
};
const xorAddress = (ip, port) => {
  const v = Buffer.alloc(8);
  v.writeUInt8(1, 1); v.writeUInt16BE(port ^ (MAGIC >>> 16), 2);
  v.writeUInt32BE((ip.split('.').reduce((n, o) => (n << 8) | Number(o), 0) ^ MAGIC) >>> 0, 4);
  return v;
};
const attrs = (msg) => {
  const out = new Map();
  for (let at = 20; at + 4 <= msg.length;) {
    const type = msg.readUInt16BE(at), len = msg.readUInt16BE(at + 2);
    if (!out.has(type)) out.set(type, { at, value: msg.subarray(at + 4, at + 4 + len) });
    at += 4 + len + ((4 - (len % 4)) % 4);
  }
  return out;
};
// HMAC-SHA1 over the message up to its MESSAGE-INTEGRITY, the length counting that attribute.
const integrity = (key, msg, end) => {
  const head = Buffer.from(msg.subarray(0, end));
  head.writeUInt16BE(end - 20 + 24, 2);
  return crypto.createHmac('sha1', key).update(head).digest();
};
const message = (type, tid, parts, key = null) => {
  let body = Buffer.concat(parts);
  const head = Buffer.alloc(20);
  head.writeUInt16BE(type, 0); head.writeUInt16BE(body.length, 2); head.writeUInt32BE(MAGIC, 4); tid.copy(head, 8);
  let msg = Buffer.concat([head, body]);
  if (key) msg = Buffer.concat([msg, attr(A.INTEGRITY, integrity(key, msg, msg.length))]);
  msg.writeUInt16BE(msg.length - 20, 2);
  return msg;
};

export const startTurn = async ({ username = 'ann', password = 'pw' } = {}) => {
  const sock = dgram.createSocket('udp4');
  const key = crypto.createHash('md5').update(`${username}:${REALM}:${password}`).digest();
  const turn = { allocated: 0, refused: 0, url: '', close: () => sock.close() };
  sock.on('message', (msg, from) => {
    if (msg.length < 20 || msg.readUInt32BE(4) !== MAGIC) return;
    const type = msg.readUInt16BE(0), tid = msg.subarray(8, 20), a = attrs(msg);
    if (type & 0x0110) return;   // an indication or a response: nothing to answer
    const method = type & 0x3eef;
    const mi = a.get(A.INTEGRITY);
    const ok = mi && a.get(A.USERNAME)?.value.toString() === username && integrity(key, msg, mi.at).equals(mi.value);
    if (!ok) {
      if (method === 0x003) turn.refused += mi ? 1 : 0;
      const error = Buffer.concat([Buffer.from([0, 0, 4, 1]), Buffer.from('Unauthorized')]);
      sock.send(message(0x0110 | method, tid, [attr(A.ERROR, error), attr(A.REALM, Buffer.from(REALM)), attr(A.NONCE, Buffer.from('n0nce'))]), from.port, from.address);
      return;
    }
    const lifetime = Buffer.alloc(4); lifetime.writeUInt32BE(600);
    const parts = method === 0x003
      ? [attr(A.RELAYED, xorAddress(HOST, sock.address().port + 1)), attr(A.MAPPED, xorAddress(from.address, from.port)), attr(A.LIFETIME, lifetime)]
      : method === 0x004 ? [attr(A.LIFETIME, lifetime)] : [];
    if (method === 0x003) turn.allocated += 1;
    sock.send(message(0x0100 | method, tid, parts, key), from.port, from.address);
  });
  await new Promise((r) => sock.bind(0, HOST, r));
  turn.url = `turn:${HOST}:${sock.address().port}`;
  return turn;
};
