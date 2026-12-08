// The OS-level half of fullscreen: the Fullscreen API on the document. The in-app layer
// (layer.js) is the other half; 'screen' mode runs both, 'window' mode the layer alone.
// Desktop twin: FullscreenMode.cpp showFullScreen()/showNormal().

const doc = () => (typeof document === 'undefined' ? null : document);

export const isScreenFull = () => !!doc()?.fullscreenElement;

// Keyboard Lock (Chromium): a tap of Escape reaches the page, so a band or a selection drops before the
// mode does; holding it still leaves. Elsewhere the browser keeps Escape to itself.
const keyboard = () => globalThis.navigator?.keyboard;
const lockEscape = () => { try { keyboard()?.lock?.(['Escape'])?.catch?.(() => {}); } catch { /* refused */ } };
const unlockEscape = () => { try { keyboard()?.unlock?.(); } catch { /* never locked */ } };

// Resolves false when the page may not go fullscreen (no user activation, an iframe without
// allow="fullscreen", no API): the caller keeps the in-window layer instead.
let refusal = '';
export const enterScreen = async () => {
  const el = doc()?.documentElement;
  refusal = '';
  if (!el?.requestFullscreen) { refusal = 'no Fullscreen API'; return false; }
  if (isScreenFull()) { lockEscape(); return true; }
  try { await el.requestFullscreen({ navigationUI: 'hide' }); lockEscape(); return true; } catch (e) {
    refusal = String(e?.message || e || 'refused');
    return false;
  }
};
// Why the last enterScreen came back false ('' when it did not): the browser's own words.
export const screenRefusal = () => refusal;

export const exitScreen = async () => {
  unlockEscape();
  if (!isScreenFull() || !doc().exitFullscreen) return;
  try { await doc().exitFullscreen(); } catch { /* already left */ }
};

// Returns the unsubscribe.
export const onScreenChange = (cb) => {
  const d = doc();
  if (!d?.addEventListener) return () => {};
  const fn = () => cb(isScreenFull());
  d.addEventListener('fullscreenchange', fn);
  return () => d.removeEventListener('fullscreenchange', fn);
};

// An exit this long (ms) before the tab went behind was not the switch's: it settles nothing on the return.
const TAB_SWITCH_MS = 1000;
// The screen ending without us (`isOurs()`: the layer was on it), or the tab going behind on it, leaves via `leave`; a tab
// switch shrinks the window meanwhile, so `onReturn(capture())` settles it once shown (user report: the frame sat far down).
export const onScreenExit = ({ isOurs, capture, leave, onReturn }) => {
  const d = doc();
  let held = null, exitedAt = -Infinity;
  const out = () => { held = capture(); exitedAt = Date.now(); leave(); };
  const off = onScreenChange((full) => { if (!full && isOurs()) out(); });
  const seen = () => {
    if (d.hidden) {
      if (isOurs()) out();
      else if (Date.now() - exitedAt > TAB_SWITCH_MS) held = null;
      return;
    }
    if (held && !isOurs()) onReturn(held);
    held = null;
  };
  d?.addEventListener?.('visibilitychange', seen);
  return () => { off(); d?.removeEventListener?.('visibilitychange', seen); };
};
