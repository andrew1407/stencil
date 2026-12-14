import { setZoomInputValue } from '../../../utils/zoomOverlay.js';
import { zoomAroundCenter } from '../../../core/zoom/animation.js';
import {
  zoomStepAt, ZOOM_HOLD_STEP, ZOOM_CLICK_FACTOR, ZOOM_HOLD_RATE, ZOOM_CLICK_FACTOR_BIG, ZOOM_HOLD_RATE_BIG,
} from '../../../core/zoom/pan.js';

// The fit drag's rate over − or + (ui/drag/zoomDrag.js): HOLD_STEP every HOLD_REPEAT_MS.
export const HOLD_STEP = ZOOM_HOLD_STEP;
export const HOLD_REPEAT_MS = 90;
// A press's click factor and held rate per second; BIG is the Shift zoom keys'.
export const PRESS = Object.freeze({ factor: ZOOM_CLICK_FACTOR, rate: ZOOM_HOLD_RATE });
export const PRESS_BIG = Object.freeze({ factor: ZOOM_CLICK_FACTOR_BIG, rate: ZOOM_HOLD_RATE_BIG });
// ms: a press released sooner is a click — the held zoom has not yet reached the click's factor.
export const clickMs = (kind = PRESS) => 1000 * Math.log(kind.factor) / Math.log(kind.rate);
export const CLICK_MS = clickMs(PRESS);
// ms the rest of a click glides in; desktop twin desktop/src/app/drag/zoomPress.cpp.
export const LAND_MS = 150;

// One continuous step about the viewport centre; sign is +1 zoom-in, −1 zoom-out.
export const holdStep = (zp, sign) => {
  const t = zp.clampScale(zp.app.scale + sign * zoomStepAt(zp.app.scale, HOLD_STEP));
  setZoomInputValue(Math.round(t * 100));
  zoomAroundCenter(zp, t);
};

// The zoom `ms` into a press from z0, and where a click lands.
export const heldZoom = (z0, sign, ms, kind = PRESS) => z0 * kind.rate ** (sign * ms / 1000);
export const clickZoom = (z0, sign, kind = PRESS) => z0 * kind.factor ** sign;

const browserClock = {
  now: () => performance.now(),
  frame: (fn) => requestAnimationFrame(fn),
  cancelFrame: (id) => cancelAnimationFrame(id),
};

// A zoom press, from a button or a key: the zoom moves from press() on at the held rate and stops on
// release(); a release before the click window ends glides on to the click's factor.
export function createZoomPress(zp, clock = browserClock) {
  let raf = null;
  let before = null;
  let pressedAt = null;
  let sign = 1;
  let kind = PRESS;
  let landing = null;   // a click's glide: { from, to, at }
  const show = (s) => zp.restoreAnchor({ ...before, fit: false, scale: zp.clampScale(s) });
  const stop = () => {
    if (raf !== null) clock.cancelFrame(raf);
    raf = null;
    pressedAt = null;
    landing = null;
  };
  const tick = () => {
    raf = null;
    const t = clock.now();
    if (pressedAt !== null) show(heldZoom(before.scale, sign, t - pressedAt, kind));
    else if (landing) {
      const p = Math.min(1, (t - landing.at) / LAND_MS);
      show(landing.from * (landing.to / landing.from) ** (1 - (1 - p) ** 2));
      if (p >= 1) { landing = null; return; }
    } else return;
    raf = clock.frame(tick);
  };
  const release = () => {
    if (pressedAt === null) return;
    const held = clock.now() - pressedAt;
    stop();
    if (held >= clickMs(kind)) return;
    const to = zp.clampScale(clickZoom(before.scale, sign, kind));
    if (zp.app.zoomInstant?.()) { show(to); return; }
    landing = { from: zp.app.scale, to, at: clock.now() };
    raf = clock.frame(tick);
  };
  const press = (s, k = PRESS) => {
    const gliding = landing?.to;
    stop();
    const anchor = zp.viewAnchor?.() ?? null;
    before = anchor && gliding ? { ...anchor, scale: gliding, fit: false } : anchor;
    if (!before) return;
    if (gliding) show(gliding);
    sign = s;
    kind = k;
    pressedAt = clock.now();
    raf = clock.frame(tick);
  };
  const tap = (s, k = PRESS) => { press(s, k); release(); };
  // The view the press began from, while it is still a click; past that the zoom on screen is the one to keep.
  const pressAnchor = () => (pressedAt !== null && clock.now() - pressedAt < clickMs(kind) ? before : null);
  return { press, release, tap, stop, pressed: () => pressedAt !== null, pressAnchor };
}

// The − / + buttons, sign +1 zoom-in, −1 zoom-out. The handle stops the press and reports the view it started from.
export function setupHoldZoom(zp, btn, sign, clock = browserClock) {
  const zoom = createZoomPress(zp, clock);
  btn.addEventListener('mousedown', e => {
    if (e.button !== 0) return;
    e.preventDefault();
    zoom.press(sign);
  });
  btn.addEventListener('mouseup', zoom.release);
  btn.addEventListener('mouseleave', zoom.stop);
  window.addEventListener('mouseup', zoom.release);
  return { stop: zoom.stop, pressAnchor: zoom.pressAnchor };
}
