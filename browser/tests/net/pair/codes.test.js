// codes.json walked by codes.js and verify.js: decode vectors, round trips, every malformed
// code's reason, fingerprint extraction and the verification code.
import { test } from 'node:test';
import assert from 'node:assert';
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };
import { encodeCode, decodeCode, codeKind, newSecret, fromBase64Url } from '../../../js/net/pair/rtc/codes.js';
import { sdpFingerprint, verificationCode, verificationOfSdp } from '../../../js/net/pair/rtc/verify.js';
import { CODES } from '../../helpers/pairRig.js';

test('codes.json decode: every pinned code decodes to its payload', async () => {
  for (const c of CODES.decode) assert.deepEqual(await decodeCode(c.kind, c.code), c.payload, c.name);
});

test('codes.json roundTrip: encode then decode is the identity', async () => {
  for (const c of CODES.roundTrip) {
    const code = await encodeCode(c.kind, c.payload);
    assert.equal(codeKind(code), c.kind);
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

test('which kind a paste is reads its white space as the decoder does: ASCII only, anywhere', () => {
  assert.equal(codeKind(' \t\r\nSTENCIL-OFFER-1:abc'), 'offer');
  assert.equal(codeKind('STENCIL-\nANSWER-1:abc'), 'answer', 'a line break the decoder strips');
  assert.equal(codeKind(' STENCIL-OFFER-1:abc'), '', 'a no-break space is no white space the decoder strips');
  assert.equal(codeKind(' STENCIL-OFFER-1:abc'), '');
});

test('a paste past code.maxCodeChars is refused as it is read, however long', async () => {
  const huge = PAIR.code.offerPrefix + 'A'.repeat(PAIR.code.maxCodeChars * 300);
  const started = Date.now();
  await assert.rejects(decodeCode('offer', huge), (e) => e.reason === 'tooLong');
  assert.ok(Date.now() - started < 1000, 'never scanned whole');
  const spaced = ' '.repeat(PAIR.code.maxCodeChars * 2) + PAIR.code.offerPrefix;
  await assert.rejects(decodeCode('offer', spaced), (e) => e.reason !== 'tooLong', 'white space does not count');
});
