// ── The anthropic session key (llm-providers.md §5) ─────────────────────
// The user's own Anthropic key, held in THIS tab's sessionStorage as { key, expiresAt } for at most
// providers.json sessionKey.ttlMinutes: a reload keeps it, a new tab starts without it, and it never
// reaches localStorage, a file, a URL or a log. Twin: browser-extension/src/llm/sessionKey.js.
import PROVIDERS_ASSET from '../../../common/config/llm/providers.json' with { type: 'json' };
import { sessionRecord } from '../utils/sessionRecord.js';

export const SESSION_KEY_ITEM = 'stencil_llm_session_key';
export const SESSION_KEY_TTL_MS = PROVIDERS_ASSET.providers.anthropic.sessionKey.ttlMinutes * 60_000;

const held = sessionRecord(SESSION_KEY_ITEM, SESSION_KEY_TTL_MS, (rec) => typeof rec.key === 'string' && !!rec.key);

export const forgetSessionKey = () => held.forget();

// The held { key, expiresAt }, or null; an expired or malformed record is dropped on the way.
export const readSessionKey = (now = Date.now()) => {
  const rec = held.read(now);
  return rec && { key: rec.key, expiresAt: rec.expiresAt };
};

export const sessionKey = (now = Date.now()) => readSessionKey(now)?.key || '';

// Holds `key` for the TTL from `now` and returns its expiry; an empty key forgets. 0 = not held.
export const setSessionKey = (key, now = Date.now()) => {
  const k = String(key ?? '').trim();
  if (!k) { forgetSessionKey(); return 0; }
  return held.write({ key: k }, now);
};
