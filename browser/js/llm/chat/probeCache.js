// The shared provider-status probe (llm-contract.md §7): the chat panel's gear and the
// context-menu chat's gear show one dot, so the last probe is kept here, keyed by the settings
// that produced it, for a short time. Nothing here touches the DOM.
export const PROBE_TTL_MS = 15_000;
const settingsKey = (s) => [s?.provider, s?.baseUrl, s?.model, s?.serverUrl].join('|');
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
