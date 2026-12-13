// codes.json walked by codes.js and verify.js: decode vectors, round trips, every malformed
// code's reason, fingerprint extraction and the verification code.
import { test } from 'node:test';
import assert from 'node:assert';
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };
import { encodeCode, decodeCode, newSecret, fromBase64Url } from '../../../js/net/pair/rtc/codes.js';
import { sdpFingerprint, verificationCode, verificationOfSdp } from '../../../js/net/pair/rtc/verify.js';
import { CODES } from '../../helpers/pairRig.js';

test('codes.json decode: every pinned code decodes to its payload', async () => {
  for (const c of CODES.decode) assert.deepEqual(await decodeCode(c.kind, c.code), c.payload, c.name);
});

test('codes.json roundTrip: encode then decode is the identity', async () => {
  for (const c of CODES.roundTrip) {
    const code = await encodeCode(c.kind, c.payload);
    assert.ok(code.startsWith(c.kind === 'offer' ? PAIR.code.offerPrefix : PAIR.code.answerPrefix));
    assert.deepEqual(await decodeCode(c.kind, code), c.payload);
  }
});

test('codes.json malformed: each bad code is refused with its reason', async () => {
  for (const c of CODES.malformed) {
    const code = c.fill ? PAIR.code.offerPrefix + 'A'.repeat(c.fill) : c.code;
    await assert.rejects(decodeCode(c.kind, code), (e) => e.reason === c.error, c.name);
  }
});

test('a fresh secret is code.secretBytes random bytes', () => {
  const a = newSecret();
  assert.equal(fromBase64Url(a).length, PAIR.code.secretBytes);
  assert.notEqual(a, newSecret());
});

test('codes.json fingerprints and verify: the same code from either side', async () => {
  for (const c of CODES.fingerprints) assert.equal(sdpFingerprint(c.sdp), c.fingerprint, c.name);
  for (const c of CODES.verify) assert.equal(await verificationCode(c.a, c.b), c.code);
  const [a, b] = CODES.fingerprints;
  assert.equal(await verificationOfSdp(a.sdp, b.sdp), await verificationOfSdp(b.sdp, a.sdp));
  assert.equal(await verificationOfSdp(a.sdp, 'v=0'), '');
});

// A paste whose characters count their own reads: how far the decoder walked, with no clock.
const countedPaste = (length, charAt) => {
  const paste = { reads: 0 };
  return new Proxy(paste, { get: (o, k) => (k === 'length' ? length : k === 'reads' ? o.reads : (o.reads += 1, charAt(Number(k)))) });
};

test('a paste past code.maxCodeChars is refused as it is read, however long', async () => {
  const max = PAIR.code.maxCodeChars;
  const prefix = PAIR.code.offerPrefix;
  const huge = countedPaste(max * 300, (i) => prefix[i] ?? 'A');
  await assert.rejects(decodeCode('offer', huge), (e) => e.reason === 'tooLong');
  assert.equal(huge.reads, max + 1, 'read to one past the cap, never whole');
  await assert.rejects(decodeCode('offer', prefix + 'A'.repeat(max * 3)), (e) => e.reason === 'tooLong', 'a real string the same');
  const gaps = max * 2;
  const spaced = countedPaste(gaps + prefix.length, (i) => (i < gaps ? ' \t\r\n'[i % 4] : prefix[i - gaps]));
  await assert.rejects(decodeCode('offer', spaced), (e) => e.reason === 'truncated', 'white space does not count');
  assert.equal(spaced.reads, gaps + prefix.length, 'white space is read through, for the code after it');
  for (const v of [null, undefined, 7, {}]) await assert.rejects(decodeCode('offer', v), (e) => e.reason === 'prefix', 'not a text');
});
