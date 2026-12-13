// Hover the pointer did not end (user report). Chrome keeps :hover on an element hidden under the pointer by a
// display:none ancestor (the tool rows entering fullscreen) through every later move, and only a re-insert clears it;
// a window losing focus, going fullscreen or hidden keeps its hover until the page sees a move.
// Desktop twin: support/modal/hoverResync.cpp.
export const HOVER_STALE_CLASS = 'hover-stale';
const PRESSABLE = 'button, a[href], label, summary, [role="button"], [role="tab"], [role="menuitem"]';
const SWEEP_MS = 100;
// A re-insert would reset a frame, a player or a custom element's own wiring: those keep a stuck hover.
const KEEP = 'iframe, video, audio, canvas, object, embed';

// Every element Chrome calls hovered that is not on the pointer's own path, deepest first; one re-insert each.
export const clearStuckHovers = (doc, path) => {
  const on = new Set(path);
  const stuck = [...doc.querySelectorAll(':hover')].filter((el) => !on.has(el));
  const leaves = stuck.filter((el) => !stuck.some((o) => o !== el && el.contains(o)));
  let cleared = 0;
  for (const el of leaves) {
    const parent = el.parentNode;
    const custom = [el, ...el.querySelectorAll('*')].some((n) => n.localName.includes('-'));
    if (!parent || custom || el.contains(doc.activeElement) || el.matches(KEEP) || el.querySelector(KEEP)) continue;
    parent.insertBefore(el, el.nextSibling);
    cleared++;
  }
  return cleared;
};

export const wireHoverResync = (win = window, doc = document) => {
  let last = 0;
  const sweep = (e) => {
    const now = e.timeStamp ?? Date.now();
    if (now - last < SWEEP_MS) return;
    last = now;
    clearStuckHovers(doc, e.composedPath?.() ?? []);
  };
  win.addEventListener('pointermove', sweep, true);
  // A driven browser checks its target before it moves the pointer: held off, that check never passes.
  if (win.navigator?.webdriver) return () => win.removeEventListener('pointermove', sweep, true);
  const body = () => doc.body;
  const stale = () => body()?.classList.add(HOVER_STALE_CLASS);
  const fresh = () => body()?.classList.remove(HOVER_STALE_CLASS);
  const hidden = () => { if (doc.visibilityState === 'hidden') stale(); };
  // A press with no move first was hit-tested while held off, so it hit the body: its click goes on to the control.
  // Armed for that press's own click only: the next press disarms it, so a press that made none never redirects a later one.
  let relay = null;
  const disarm = () => { if (relay) win.removeEventListener('click', relay, true); relay = null; };
  const press = (e) => {
    disarm();
    if (!body()?.classList.contains(HOVER_STALE_CLASS)) return;
    fresh();
    const hit = doc.elementFromPoint?.(e.clientX, e.clientY)?.closest?.(PRESSABLE);
    if (!hit) return;
    relay = (c) => { relay = null; if (!hit.contains(c.target)) { c.stopPropagation(); hit.click(); } };
    win.addEventListener('click', relay, { capture: true, once: true });
  };
  win.addEventListener('blur', stale);
  doc.addEventListener('fullscreenchange', stale);
  doc.addEventListener('visibilitychange', hidden);
  win.addEventListener('pointermove', fresh, true);
  win.addEventListener('pointerdown', press, true);
  // A file dragged in from another window, or a wheel turn, sends no move: either ends the hold, so the
  // next event lands on the element under the pointer.
  win.addEventListener('dragenter', fresh, true);
  win.addEventListener('wheel', fresh, { capture: true, passive: true });
  return () => {
    win.removeEventListener('pointermove', sweep, true);
    win.removeEventListener('blur', stale);
    doc.removeEventListener('fullscreenchange', stale);
    doc.removeEventListener('visibilitychange', hidden);
    win.removeEventListener('pointermove', fresh, true);
    win.removeEventListener('pointerdown', press, true);
    win.removeEventListener('dragenter', fresh, true);
    win.removeEventListener('wheel', fresh, true);
    disarm();
    fresh();
  };
};
