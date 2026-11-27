// An invite code read and rewritten by the harness itself (contracts/pair §8): the prefix, then
// unpadded base64url of a u32 big-endian JSON length and the zlib-deflated JSON `{sdp, secret, name}`.
// `withWrongSecret` is the same invite under a secret its host never made (§5 `bye badSecret`).
import crypto from 'node:crypto';
import zlib from 'node:zlib';
import { readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';

const PAIR = JSON.parse(readFileSync(fileURLToPath(new URL('../../../common/config/pair.json', import.meta.url)), 'utf8'));
const PREFIX = PAIR.code.offerPrefix;

export const decodeOffer = (code) => {
  const text = String(code).replace(/[ \t\r\n]+/g, '');
  if (!text.startsWith(PREFIX)) throw new Error(`not an invite code: ${text.slice(0, 24)}…`);
  const raw = Buffer.from(text.slice(PREFIX.length), 'base64url');
  const json = zlib.inflateSync(raw.subarray(4));
  if (json.length !== raw.readUInt32BE(0)) throw new Error('invite code: the declared length is not the inflated one');
  return JSON.parse(json.toString('utf8'));
};

export const encodeOffer = (payload) => {
  const json = Buffer.from(JSON.stringify(payload), 'utf8');
  const head = Buffer.alloc(4);
  head.writeUInt32BE(json.length);
  return PREFIX + Buffer.concat([head, zlib.deflateSync(json)]).toString('base64url');
};

export const withWrongSecret = (code) => {
  const offer = decodeOffer(code);
  let secret = offer.secret;
  while (secret === offer.secret) secret = crypto.randomBytes(PAIR.code.secretBytes).toString('base64url');
  return encodeOffer({ ...offer, secret });
};
