// What a new pairing guest may do until its host says otherwise (contracts/pair §6b): pair.json's default
// ('view') unless Visuals & settings chose 'edit', under its own localStorage key. Every invite, tab invite
// and joiner starts at it. Desktop twin: net/pair/PairConfig.hpp newGuestAccess.
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };

export const PAIR_ACCESS_KEY = 'drawingApp_pairAccess';
const ls = () => (typeof localStorage !== 'undefined' ? localStorage : null);
// §6b: what a guest may do; any other word is no access.
export const isAccess = (a) => PAIR.access.levels.includes(a);
const valid = (v) => (isAccess(v) ? v : PAIR.access.default);

// Read at each use, so another tab's choice holds here too; this session's own where storage refused it.
let refused = null;
const read = () => {
  if (refused) return refused;
  try { return valid(ls()?.getItem(PAIR_ACCESS_KEY)); } catch { return PAIR.access.default; }
};
const watchers = new Set();

export const newGuestAccess = () => read();
// `cb(access)` after each change: an open Pairing window's untouched choices follow it. Returns the unsubscribe.
export const onNewGuestAccess = (cb) => { watchers.add(cb); return () => watchers.delete(cb); };

// An unknown word stores the default.
export const setNewGuestAccess = (v) => {
  const was = read(), access = valid(v);
  try { ls().setItem(PAIR_ACCESS_KEY, access); refused = null; } catch { refused = access; }
  if (access !== was) for (const cb of watchers) cb(access);
  return access;
};

// Tests only: forget this session's choice and read the store again.
export const reloadNewGuestAccess = () => { refused = null; return read(); };
