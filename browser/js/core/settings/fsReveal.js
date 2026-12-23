// Whether fullscreen's edges bring anything in (Visuals ▸ Reveal panels at the edges): on unless turned off,
// under its own localStorage key. Off, no edge reveals the strip, the list or a chat, and the chat's lock goes.
// Desktop twin: io/fileStore.hpp Settings::fsEdgeReveal.
import { lookItem, setLookItem } from './tabLook.js';

export const FS_REVEAL_KEY = 'drawingApp_fsEdgeReveal';

// This session's own where storage refused it.
let refused = null;
const read = () => {
  if (refused !== null) return refused;
  try { return lookItem(FS_REVEAL_KEY) !== 'off'; } catch { return true; }
};
const watchers = new Set();

export const fsEdgeReveal = () => read();
// `cb(on)` after each change; returns the unsubscribe.
export const onFsEdgeReveal = (cb) => { watchers.add(cb); return () => watchers.delete(cb); };

export const announceFsEdgeReveal = () => { for (const cb of watchers) cb(read()); };

export const setFsEdgeReveal = (v) => {
  const was = read(), on = v !== false;
  try { setLookItem(FS_REVEAL_KEY, on ? null : 'off'); refused = null; } catch { refused = on; }
  if (on !== was) for (const cb of watchers) cb(on);
  return on;
};
