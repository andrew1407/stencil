// The ghost's look while it rides the pointer (drag/iconDrag.js iconGhost): under a particle mode the logo stage's
// shards (rimMotes.js) burst out of its outline while it is held still and stream behind it as a trail while it
// moves; under Neon its rim glows and pulses in the accent; under every other mode it is left as it is.
import { particleStyle } from '../../motion/motionPrefs.js';
import { headingOfState } from '../../logo/stageMotion.js';
import { dragLook, LOOK_MOTES, LOOK_NEON, GHOST_NEON_CLASS } from './mode.js';
import { joinOverlay } from './overlay.js';
import { createShards, stepShards, drawShards } from './rimMotes.js';
import { wearSourceLook, lightGhost } from './wear.js';

const SMOOTH = 0.25;   // share of each frame's speed the trail's heading takes
const IDLE = Object.freeze({ destroy() {} });

// `source`, when given, lends the ghost its own face (wear.js); a dressed ghost passes none.
export const lookGhost = (el, source = null) => {
  if (source) { wearSourceLook(el, source); lightGhost(el); }
  const look = dragLook();
  if (look === LOOK_NEON) { el.classList?.add(GHOST_NEON_CLASS); return IDLE; }
  if (look !== LOOK_MOTES) return IDLE;
  const cloud = createShards(particleStyle());
  const st = { vx: 0, vy: 0, x: NaN, y: NaN };
  const leave = joinOverlay((ctx, dt, now) => {
    const r = el.getBoundingClientRect?.();
    if (!r) return;
    const x = r.left + r.width / 2, y = r.top + r.height / 2;
    if (Number.isFinite(st.x) && dt > 0) {
      st.vx += ((x - st.x) * 1000 / dt - st.vx) * SMOOTH;
      st.vy += ((y - st.y) * 1000 / dt - st.vy) * SMOOTH;
    }
    st.x = x; st.y = y;
    stepShards(cloud, dt, r, true, headingOfState(st));
    if (ctx) drawShards(cloud, ctx, document, r, now);
  });
  return { destroy: leave, get live() { return cloud.live; } };
};
