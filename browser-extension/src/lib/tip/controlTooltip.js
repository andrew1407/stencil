// ── Control tooltip ──────────────────────────────────────────────────────────
// PORT of browser/js/ui/tip/controlTooltip.js (the extension cannot import across subprojects):
// shows a control's `data-tip` or `data-title` on hover after a short delay. No surface authors
// a native `title`. content.js parses the title into the tooltip shape; this positions and
// shows it. `[data-no-tooltip]` opts out a control that owns its own hover popup.

import { renderTip, parseTip } from './content.js';
import { surfaceIn, surfaceOut, settleSurface, rectCenter, motionMs, tipFallbackIn, tipFallbackOut,
         TIP_DUST_IN_MS, TIP_DUST_OUT_MS, TIP_SHOW_DELAY_MS } from '../motion.js';
import { comboMatchesEvent, eventCombo, parseCombo } from '../control/comboMatch.js';
import { tipsHeld, onTipsHeld } from './tipHold.js';
export { parseCombo, eventCombo, comboMatchesEvent };

// Long enough that flicking across the bar shows nothing, short enough that pausing on ONE
// control reads as responsive (shared home: motion.js; desktop SnappyTooltipStyle matches).
const SHOW_DELAY_MS = TIP_SHOW_DELAY_MS;
const SHAKE_CLASS = 'key-shake';
const SHAKE_MS = 340;       // the keycap nudge — one shot, matched to the CSS keyframes
// The tooltip is sand too (motion.js surfaceIn/surfaceOut), on the shared short tip
// clock — a toolbar sweep re-points it many times a second.
const TIP_IN_MS = TIP_DUST_IN_MS;
const TIP_OUT_MS = TIP_DUST_OUT_MS;
// While the motes gather the box may not move: the cloud was measured where the tip was placed,
// so a tip tracking the cursor mid-flight would leave its own sand behind.
let placeHeldUntil = 0;
let revealRun = 0;          // which reveal a pending landing belongs to
// The keycap nudge waits for the motes to land — a shake played mid-assembly is a move nobody
// sees — and is held so a tip dismissed mid-flight never shakes caps that are already gone.
let shakeTimer = null;
const now = () => (typeof performance !== 'undefined' ? performance.now() : Date.now());
// Dust comes from the control's centre (rectCenter); past this distance a control STRETCHED
// across its row has its centre in empty space, so the pointer is the better origin.
export const DUST_CURSOR_PX = 40;
export const dustOrigin = (centre, cursor, maxPx = DUST_CURSOR_PX) => {
  if (!centre || !cursor) return centre;
  return Math.hypot(cursor.x - centre.x, cursor.y - centre.y) > maxPx ? cursor : centre;
};
const dustPoint = (el) =>
  dustOrigin(rectCenter(el),
             lastEvent ? { x: lastEvent.clientX, y: lastEvent.clientY } : null);

let tip = null;             // the floating element (created lazily)
let curEl = null;           // element whose tooltip is currently shown/pending
let curCombos = [];         // the shortcut(s) the live tooltip is showing, in render order
let showTimer = null;
let lastEvent = null;       // last pointer event, for positioning
// A sweep across a bar skips the wake delay (desktop AppTooltip twin): the gap between two controls
// is crossed within the grace, and a tip that has just gone is followed at once. ms.
export const LEAVE_GRACE_MS = 140;
const WARM_MS = 500;
// Where no next control follows: a pointer gone onto the canvas (or out of the window) takes the tip down at once.
export const CANVAS_AREA = '#canvas-viewport';
let leaveTimer = null;
let warmUntil = 0;

// Restart-safe one-shot class: pressing the same shortcut twice must shake twice, and
// re-adding a class the element already carries replays nothing.
const flashClass = (el, cls, ms) => {
  clearTimeout(el.__flashTimer);
  el.classList.remove(cls);
  void el.offsetWidth;   // force a reflow so re-adding the class restarts the animation
  el.classList.add(cls);
  el.__flashTimer = setTimeout(() => el.classList.remove(cls), motionMs(ms));
};

const ensureTip = () => {
  if (tip) return tip;
  tip = document.createElement('div');
  tip.id = 'app-tooltip';
  tip.setAttribute('role', 'tooltip');
  document.body.appendChild(tip);
  void tip.offsetWidth;   // flush the new node's style, else the first show can't transition
  return tip;
};

// Prefer the live composed data-tip (carries the "(combo)" hint + "— reason"), else data-title.
const textFor = (el) => (el.dataset && (el.dataset.tip || el.dataset.title)) || '';

const place = (e) => {
  if (!tip || !e) return;
  if (now() < placeHeldUntil) return;   // the motes are still on their way to this box
  const pad = 10;
  // offsetWidth/Height, NOT a client rect: the entry transform scales the box while it plays, so a
  // rect measured mid-flight would clamp against a tooltip 3% too small. Transforms miss layout.
  const r = { width: tip.offsetWidth, height: tip.offsetHeight };
  let x = e.clientX + 14;
  let y = e.clientY + 18;
  if (x + r.width + pad > window.innerWidth) x = window.innerWidth - r.width - pad;
  if (y + r.height + pad > window.innerHeight) y = e.clientY - r.height - 12;
  if (x < pad) x = pad;
  if (y < pad) y = pad;
  tip.style.left = `${x}px`;
  tip.style.top = `${y}px`;
};

// `instant`: gone with no dust out, and any cloud it is still trailing swept (a drag's hold).
const hide = ({ instant = false } = {}) => {
  clearTimeout(showTimer);
  clearTimeout(shakeTimer);
  clearTimeout(leaveTimer);
  showTimer = shakeTimer = leaveTimer = null;
  warmUntil = 0;
  curCombos = [];
  const owner = curEl;
  curEl = null;
  if (!tip) return;
  // The class goes NOW either way: the cloud owns its own lifetime, never the end state.
  if (tip.classList.contains('visible') && !instant) {
    // Back into its control, never toward the pointer that already moved on.
    const home = rectCenter(owner) || dustPoint(owner);
    if (!surfaceOut(tip, home, { ms: TIP_OUT_MS })) tipFallbackOut(tip, home);
  }
  else settleSurface(tip);
  placeHeldUntil = 0;
  revealRun += 1;
  tip.classList.remove('visible');
};

const reveal = (el) => {
  if (tipsHeld()) return false;
  const txt = textFor(el);
  if (!txt) return false;
  const html = renderTip(txt);
  if (!html) return false;
  const t = ensureTip();
  t.innerHTML = html;         // renderTip escapes every value it interpolates
  // renderTip's parse, in .tip-combo span order, so a keystroke matches the cap it drew.
  curCombos = parseTip(txt).keys;
  t.classList.add('visible');
  placeHeldUntil = 0;
  place(lastEvent);
  // Placed first, so the motes stream at the box the tip will actually occupy.
  const dusted = surfaceIn(t, dustPoint(el), { ms: TIP_IN_MS });
  clearTimeout(shakeTimer);
  // Held where its flight aims until it is seen, then the keycaps nudge: a nudge or a move under the
  // flight is lost, or jumps the tip as it lands. A tip gone meanwhile (its run moved on) does neither.
  const run = ++revealRun;
  const landed = () => { if (run !== revealRun) return; shakeTimer = null; placeHeldUntil = 0; shakeKeys(t); };
  placeHeldUntil = Infinity;
  if (dusted) shakeTimer = setTimeout(landed, motionMs(TIP_IN_MS));
  else if (!tipFallbackIn(t, dustPoint(el), landed)) landed();
  return true;
};

// Every keycap nudges once as the tip lands, so the eye goes to the shortcut. flashClass is
// restart-safe, so re-pointing the one shared tooltip shakes the NEW caps instead of stacking.
const shakeKeys = (t) => {
  t.querySelectorAll('.tip-key').forEach(cap => flashClass(cap, SHAKE_CLASS, SHAKE_MS));
};

// A shortcut pressed while its own control's tooltip is up shakes the cap that spells it and
// reports the hit, so the caller keeps the tooltip up. Every other key still dismisses it.
const shakeMatchingKeys = (e) => {
  if (!tip || !tip.classList.contains('visible') || curCombos.length === 0) return false;
  const spans = tip.querySelectorAll('.tip-combo');
  let hit = false;
  curCombos.forEach((combo, i) => {
    if (!spans[i] || !comboMatchesEvent(combo, e)) return;
    hit = true;
    spans[i].querySelectorAll('.tip-key').forEach(cap => flashClass(cap, SHAKE_CLASS, SHAKE_MS));
  });
  return hit;
};

// Drop the tip now, for a caller opening its own popup over the control (tier 100003 buries it).
export const dismissTip = () => hide();

export const initTooltips = () => {
  if (typeof document === 'undefined') return;
  onTipsHeld(() => hide({ instant: true }));
  document.addEventListener('pointerover', (e) => {
    lastEvent = e;
    if (tipsHeld()) return;
    // A control owning its own hover popup (the "?" badge and .hints-popup) opts out — a floating
    // copy of the same text is the tooltip said twice. Tested on the TARGET, not an ancestor.
    if (e.target.closest && e.target.closest('[data-no-tooltip]')) { hide(); return; }
    // The owner can VANISH under the pointer, and a detached element never fires pointerout — so
    // the tooltip would hang there describing a control that is gone.
    if (curEl && curEl.isConnected === false) hide();
    const el = e.target.closest ? e.target.closest('[data-tip], [data-title]') : null;
    // Still inside the active target (moved onto its child icon) -> keep showing, UNLESS that child
    // carries its own text: a status dot inside a row label describes ITSELF (desktop parity).
    if (curEl && curEl.contains(e.target) && (!el || el === curEl)) { clearTimeout(leaveTimer); leaveTimer = null; return; }
    if (!el || el === curEl) return;
    // Mid-sweep (one up, or one just gone) the next control's tip comes at once, but as its own:
    // the old one leaves into its control and the new one enters from this one.
    const sweeping = (!!tip && tip.classList.contains('visible')) || now() < warmUntil;   // before hide() clears it
    hide();
    curEl = el;
    if (sweeping) { if (!reveal(el)) hide({ instant: true }); return; }
    showTimer = setTimeout(() => reveal(el), SHOW_DELAY_MS);
  });
  document.addEventListener('pointermove', (e) => {
    lastEvent = e;
    // Same guard as pointerover: a sweep can produce moves with no over in between.
    if (curEl && curEl.isConnected === false) { hide(); return; }
    // Only while the pointer is on its control: once it has left, the tip stays put through the leave grace and
    // leaves from beside its control, never from wherever a flick has taken the pointer (user report).
    if (tip && tip.classList.contains('visible') && curEl?.contains(e.target)) place(e);
  });
  document.addEventListener('pointerout', (e) => {
    if (!curEl || curEl.contains(e.relatedTarget)) return;
    // A palette swap's view transition drops hover as it starts: no leave, so the tip stays rather than pour out and
    // back in as the hover returns (user report). theme-instant spans the transition (motion/surface/themeSwap.js).
    if (document.documentElement.classList?.contains('theme-instant')) return;
    if (!tip || !tip.classList.contains('visible')) { hide(); return; }
    clearTimeout(leaveTimer);
    // Only a pointer that LEFT warms the next tip: a click, key or scroll dismissed it on purpose.
    const left = () => { leaveTimer = null; hide(); warmUntil = now() + WARM_MS; };
    // The grace is for the gap between two controls; onto the canvas there is none to hand over to (user request).
    if (!e.relatedTarget || e.relatedTarget.closest?.(CANVAS_AREA)) { left(); return; }
    leaveTimer = setTimeout(left, LEAVE_GRACE_MS);
  });
  // Never let a tooltip get stuck: drop it on any scroll / click / key / blur.
  document.addEventListener('scroll', hide, true);
  document.addEventListener('pointerdown', hide, true);
  document.addEventListener('keydown', (e) => {
    // Escape always dismisses, even when a cap spells it; another matching shortcut shakes it.
    if (e.key !== 'Escape' && shakeMatchingKeys(e)) return;
    hide();
  }, true);
  window.addEventListener('blur', hide);
};
