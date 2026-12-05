// The shared provider-status probe (llm-contract.md §7): the chat panel's gear and the
// context-menu chat's gear show one dot, so the last probe is kept here, keyed by the settings
// that produced it, for a short time. Nothing here touches the DOM.
import { withSessionKey } from '../settings.js';

export const PROBE_TTL_MS = 15_000;
// The key counts too, as an FNV-1a fingerprint: a "no key" verdict must not outlive the key's entry.
const keyPrint = (k) => { let h = 0x811c9dc5; for (let i = 0; i < k.length; i++) h = Math.imul(h ^ k.charCodeAt(i), 0x01000193); return (h >>> 0).toString(36); };
const settingsKey = (raw) => {
  const s = withSessionKey(raw);
  return [s?.provider, s?.baseUrl, s?.model, s?.serverUrl, s?.apiKey ? keyPrint(String(s.apiKey)) : ''].join('|');
};
let probeEntry = null;
export const cacheProbe = (settings, probe) => {
  probeEntry = { key: settingsKey(settings), at: Date.now(), probe };
};
export const cachedProbe = (settings, now = Date.now()) => {
  if (!probeEntry || probeEntry.key !== settingsKey(settings) || now - probeEntry.at > PROBE_TTL_MS) return null;
  return probeEntry.probe;
};
export const forgetProbe = () => { probeEntry = null; };
// probe → the .conn-status class suffix (null/in-flight = amber "connecting"). Pure.
export const probeStatusClass = (probe) => (!probe || probe.ok === null ? 'connecting' : probe.ok ? 'connected' : 'error');
