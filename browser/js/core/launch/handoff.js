// A `#stencil=` payload too long for a URL crosses to the new tab over a same-origin
// BroadcastChannel: the fragment carries only `{ handoff: <token> }` and the new tab claims the
// bytes from the tab that offered them. Held in memory only (incognito-safe), evicted by TTL.
import { buildExternalLaunchUrl } from './deepLink.js';
import constants from '../../../../common/config/constants.json' with { type: 'json' };

const CHANNEL_NAME = 'stencil_handoff';
// Chrome turns a longer window.open URL into about:blank#blocked.
export const FRAGMENT_MAX = constants.LAUNCH.fragmentMaxChars;
// ms an offer waits for its tab to boot and claim it; ms a claim waits for the answer.
export const OFFER_TTL_MS = 120_000;
export const CLAIM_TIMEOUT_MS = 5_000;

const offers = new Map();   // token → { payload, timer }
let channel = null;

const closeIfIdle = () => {
  if (offers.size || !channel) return;
  channel.close();
  channel = null;
};

const drop = (token) => {
  const offer = offers.get(token);
  if (!offer) return;
  clearTimeout(offer.timer);
  offers.delete(token);
  closeIfIdle();
};

const onClaim = ({ data }) => {
  if (!data || data.type !== 'claim' || typeof data.token !== 'string') return;
  const offer = offers.get(data.token);
  if (!offer) return;
  channel.postMessage({ type: 'payload', token: data.token, payload: offer.payload });
  drop(data.token);
};

const newToken = () => (globalThis.crypto?.randomUUID?.()
  ?? `${Date.now().toString(36)}${Math.random().toString(36).slice(2)}`);

// Holds `payload` for one claim; the token, or null where tabs cannot talk.
export const offerHandoff = (payload, ttlMs = OFFER_TTL_MS) => {
  if (typeof BroadcastChannel !== 'function') return null;
  if (!channel) {
    channel = new BroadcastChannel(CHANNEL_NAME);
    channel.onmessage = onClaim;
  }
  const token = newToken();
  offers.set(token, { payload, timer: setTimeout(() => drop(token), ttlMs) });
  return token;
};

export const pendingOffers = () => offers.size;

// The URL a new tab opens for `payload`: the plain fragment when it fits, else a hand-off token.
export const launchUrlFor = (base, payload) => {
  const url = buildExternalLaunchUrl(base, payload);
  if (url.length <= FRAGMENT_MAX) return url;
  const token = offerHandoff(payload);
  if (!token) return null;
  return buildExternalLaunchUrl(base, payload.incognito ? { handoff: token, incognito: true } : { handoff: token });
};

// The offered payload, or null when no tab answers within `timeoutMs`.
export const claimHandoff = (token, timeoutMs = CLAIM_TIMEOUT_MS) => new Promise((resolve) => {
  if (typeof BroadcastChannel !== 'function' || typeof token !== 'string' || !token) { resolve(null); return; }
  const ch = new BroadcastChannel(CHANNEL_NAME);
  const finish = (value) => { clearTimeout(timer); ch.close(); resolve(value); };
  const timer = setTimeout(() => finish(null), timeoutMs);
  ch.onmessage = ({ data }) => {
    if (data && data.type === 'payload' && data.token === token) finish(data.payload ?? null);
  };
  ch.postMessage({ type: 'claim', token });
});
