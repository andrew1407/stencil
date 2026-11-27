// The assistant a paired guest sees while its host shares its chat (contracts/pair/pair-contract.md §6c):
// the host's, its status the host's `chatStatus`, and this editor's own settings locked until it ends.
// A host's own probe results are reported here too, for it to tell its guests. Desktop twin: app/chat/ChatShare.cpp.

let shared = null;   // { host, ok } while a host's chat shows; ok null until the host says
const sharedSubs = new Set();
const probeSubs = new Set();

export const sharedAssistant = () => shared;

// The host's assistant as the status dot and its table read a probe (null: this editor's own answers).
export const sharedProbe = () => (shared ? { shared: true, host: shared.host, ok: shared.ok } : null);

export const setSharedAssistant = (s) => {
  shared = s ? { host: String(s.host ?? ''), ok: typeof s.ok === 'boolean' ? s.ok : null } : null;
  for (const cb of [...sharedSubs]) cb(shared);
};

export const onSharedAssistant = (cb) => { sharedSubs.add(cb); return () => sharedSubs.delete(cb); };

// Why this editor's own assistant settings cannot be opened or changed now ('' when they can).
export const assistantLock = () => (shared
  ? `${shared.host || 'The host'} shares its assistant chat, so its assistant answers here — the settings are the host's until it stops`
  : '');

// Why the transcript shown here cannot be cleared now ('' when it can): while a host shares, it is the host's.
export const chatClearLock = () => (shared ? `${shared.host || 'The host'} shares its assistant chat, so only the host can clear it` : '');

export const reportOwnProbe = (probe) => { for (const cb of [...probeSubs]) cb(probe); };

export const onOwnProbe = (cb) => { probeSubs.add(cb); return () => probeSubs.delete(cb); };
