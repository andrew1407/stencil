// Whether fullscreen's edges bring anything in (Visuals ▸ Reveal panels at the edges): on unless turned off,
// under its own localStorage key. Off, no edge reveals the strip, the list or a chat, and the chat's lock goes.
// Desktop twin: io/fileStore.hpp Settings::fsEdgeReveal.
export const FS_REVEAL_KEY = 'drawingApp_fsEdgeReveal';
const ls = () => (typeof localStorage !== 'undefined' ? localStorage : null);

// Read at each use, so another tab's choice holds here too; this session's own where storage refused it.
let refused = null;
const read = () => {
  if (refused !== null) return refused;
  try { return ls()?.getItem(FS_REVEAL_KEY) !== 'off'; } catch { return true; }
};
const watchers = new Set();

export const fsEdgeReveal = () => read();
// `cb(on)` after each change; returns the unsubscribe.
export const onFsEdgeReveal = (cb) => { watchers.add(cb); return () => watchers.delete(cb); };

export const setFsEdgeReveal = (v) => {
  const was = read(), on = v !== false;
  try { if (on) ls().removeItem(FS_REVEAL_KEY); else ls().setItem(FS_REVEAL_KEY, 'off'); refused = null; } catch { refused = on; }
  if (on !== was) for (const cb of watchers) cb(on);
  return on;
};
