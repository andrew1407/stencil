// The TURN relay's login (contracts/pair §8): its address, username and password held in THIS tab's
// sessionStorage as one record for at most pair.json turn.sessionTtlMinutes, as the assistant's
// session key is (llm/sessionKey.js) — never localStorage, a file, a URL, a log or a code.
// Desktop twin: the session-held TURN login beside SessionKey; cli: /pair turn.
import PAIR from '../../../../../common/config/pair.json' with { type: 'json' };

export const TURN_LOGIN_ITEM = 'stencil_pair_turn';
export const TURN_LOGIN_TTL_MS = PAIR.turn.sessionTtlMinutes * 60_000;

const storage = () => {
  try { return globalThis.sessionStorage ?? null; } catch { return null; }
};

export const forgetTurnLogin = () => {
  try { storage()?.removeItem(TURN_LOGIN_ITEM); } catch { /* blocked — nothing was held */ }
};

// The held { url, username, credential, expiresAt }, or null; an expired or malformed one is dropped.
export const readTurnLogin = (now = Date.now()) => {
  let rec = null;
  try { rec = JSON.parse(storage()?.getItem(TURN_LOGIN_ITEM) ?? 'null'); } catch { /* dropped below */ }
  if (rec === null) return null;
  const ok = ['url', 'username', 'credential'].every((k) => typeof rec?.[k] === 'string' && rec[k]);
  if (ok && Number.isFinite(rec.expiresAt) && rec.expiresAt > now) return rec;
  forgetTurnLogin();
  return null;
};

// Holds the login for the TTL from `now` and returns its expiry; 0 = not held (a part missing).
export const setTurnLogin = ({ url, username, credential } = {}, now = Date.now()) => {
  const rec = { url: String(url ?? '').trim(), username: String(username ?? ''), credential: String(credential ?? '') };
  const s = storage();
  if (!rec.url || !rec.username || !rec.credential || !s) { forgetTurnLogin(); return 0; }
  rec.expiresAt = now + TURN_LOGIN_TTL_MS;
  try { s.setItem(TURN_LOGIN_ITEM, JSON.stringify(rec)); return rec.expiresAt; } catch { return 0; }
};
