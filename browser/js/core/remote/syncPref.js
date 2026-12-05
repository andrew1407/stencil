// The sync-to-server toggle: whether a fetched server project's edits push live, or stay
// edit-in-memory. Kept in localStorage beside the saved servers (net/connectionStore.js), every
// access guarded so importing this leaf in Node stays inert.

const SYNC_KEY = 'drawingApp_syncToServer';

const ls = () => (typeof localStorage !== 'undefined' ? localStorage : null);

// Defaults ON: edits to a fetched server project push live to peers. '0' makes it
// edit-in-memory only — never pushed AND never auto-saved locally.
export const getSyncToServer = () => {
  try {
    return ls()?.getItem(SYNC_KEY) !== '0';
  } catch {
    return true;
  }
};

export const setSyncToServer = (on) => {
  try {
    ls()?.setItem(SYNC_KEY, on ? '1' : '0');
  } catch {
    /* ignore — preference just won't persist */
  }
};
