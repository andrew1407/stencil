// Ctrl/⌘ tapped twice pins the cursor-coordinate readout (tooltipHover.js) as if the key were held;
// the next press of it, a context menu, Escape, a lost focus or leaving the canvas lets go.
// Desktop twin: app/meta/coordLatch.hpp.
import constants from '../../../../common/config/constants.json' with { type: 'json' };

const { doubleTapMs } = constants.POPOVER;

// press → 'on' | 'off' | null for a press of `key` at `now` (ms). A press that lets go starts no
// count; chord() voids a first tap that turned into a shortcut or a click.
export const createCoordLatch = (windowMs = doubleTapMs) => {
  let on = false;
  let tapKey = null;
  let tapAt = -Infinity;
  return {
    get on() { return on; },
    press(key, now) {
      if (on) { on = false; tapKey = null; return 'off'; }
      if (key === tapKey && now - tapAt <= windowMs) { on = true; tapKey = null; return 'on'; }
      tapKey = key;
      tapAt = now;
      return null;
    },
    chord() { tapKey = null; },
    drop() { const was = on; on = false; tapKey = null; return was; },
  };
};
