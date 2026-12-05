// The TURN relay's login (contracts/pair §8): its address, username and password held in THIS tab's
// sessionStorage as one record for at most pair.json turn.sessionTtlMinutes, as the assistant's
// session key is (llm/sessionKey.js) — never localStorage, a file, a URL, a log or a code.
// Desktop twin: the session-held TURN login beside SessionKey; cli: /pair turn.
import PAIR from '../../../../../common/config/pair.json' with { type: 'json' };
import { sessionRecord } from '../../../utils/sessionRecord.js';

export const TURN_LOGIN_ITEM = 'stencil_pair_turn';
export const TURN_LOGIN_TTL_MS = PAIR.turn.sessionTtlMinutes * 60_000;

const PARTS = ['url', 'username', 'credential'];
const held = sessionRecord(TURN_LOGIN_ITEM, TURN_LOGIN_TTL_MS, (rec) => PARTS.every((k) => typeof rec[k] === 'string' && rec[k]));

export const forgetTurnLogin = () => held.forget();

// The held { url, username, credential, expiresAt }, or null; an expired or malformed one is dropped.
export const readTurnLogin = (now = Date.now()) => held.read(now);

// Holds the login for the TTL from `now` and returns its expiry; 0 = not held (a part missing).
export const setTurnLogin = ({ url, username, credential } = {}, now = Date.now()) => {
  const rec = { url: String(url ?? '').trim(), username: String(username ?? ''), credential: String(credential ?? '') };
  if (!rec.url || !rec.username || !rec.credential) { forgetTurnLogin(); return 0; }
  return held.write(rec, now);
};
