// One record held in THIS tab's sessionStorage until its `expiresAt`: the assistant's session key
// (llm/sessionKey.js) and the pairing's TURN login (net/pair/rtc/turnLogin.js). Never localStorage.

// Absent under Node, and a blocked origin throws on the mere property read.
export const tabStorage = () => {
  try { return globalThis.sessionStorage ?? null; } catch { return null; }
};

// `valid(rec)` judges the parsed record's own fields; an expired, malformed or invalid one is dropped.
export const sessionRecord = (item, ttlMs, valid) => {
  const forget = () => {
    try { tabStorage()?.removeItem(item); } catch { /* blocked — nothing was held */ }
  };
  const read = (now = Date.now()) => {
    let raw = null;
    try { raw = tabStorage()?.getItem(item) ?? null; } catch { return null; }
    if (raw === null) return null;
    let rec = null;
    try { rec = JSON.parse(raw); } catch { /* malformed — dropped below */ }
    if (rec && valid(rec) && Number.isFinite(rec.expiresAt) && rec.expiresAt > now) return rec;
    forget();
    return null;
  };
  // Holds `fields` for the TTL from `now` and returns its expiry; 0 = not held.
  const write = (fields, now = Date.now()) => {
    const s = tabStorage();
    if (!s) return 0;
    const expiresAt = now + ttlMs;
    try { s.setItem(item, JSON.stringify({ ...fields, expiresAt })); return expiresAt; } catch { return 0; }
  };
  return { read, write, forget };
};
