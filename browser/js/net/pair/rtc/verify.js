// The verification code both sides show: SHA-256 over the two sorted DTLS fingerprints, as
// `verify.digits` digits (contracts/pair/pair-contract.md §8).
// Desktop twin: desktop/src/net/pair/rtc/PairCodes.cpp; corpus common/fixtures/pair/codes.json.
import PAIR from '../../../../../common/config/pair.json' with { type: 'json' };
import { sha256 } from '../../../core/sha256.js';

const LINE = /^a=fingerprint:(\S+) ([0-9a-fA-F:]+)\s*$/;

// Each `a=fingerprint` line normalized, or null when one is not `<alg> <hex digits and colons>`.
const fingerprints = (sdp) => {
  const out = new Set();
  for (const line of String(sdp ?? '').split('\n')) {
    if (!line.startsWith('a=fingerprint:')) continue;
    const m = LINE.exec(line.replace(/\r$/, ''));
    if (!m) return null;
    out.add(`${m[1].toLowerCase()} ${m[2].toUpperCase()}`);
  }
  return out;
};

// DTLS may check any `a=fingerprint` line, so an SDP naming two that differ, or one past reading, is refused (§8).
export const fingerprintsRefused = (sdp) => {
  const all = fingerprints(sdp);
  return !all || all.size > 1;
};

// `<alg lower-case> <HEX UPPER-CASE WITH COLONS>`, or null when the SDP names none, two that differ or a malformed one.
export const sdpFingerprint = (sdp) => {
  const all = fingerprints(sdp);
  return all?.size === 1 ? [...all][0] : null;
};

export const verificationCode = async (a, b) => {
  const text = [a, b].sort().join('\n');
  const d = await sha256(new TextEncoder().encode(text));
  const n = new DataView(d.buffer).getUint32(0);
  const digits = PAIR.verify.digits;
  return String(n % 10 ** digits).padStart(digits, '0');
};

// The code for a local and a remote SDP, or '' when either lacks a fingerprint.
export const verificationOfSdp = async (localSdp, remoteSdp) => {
  const a = sdpFingerprint(localSdp);
  const b = sdpFingerprint(remoteSdp);
  return a && b ? verificationCode(a, b) : '';
};
