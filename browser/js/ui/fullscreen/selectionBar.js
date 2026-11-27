// The fullscreen selection overlay coming and going on the motion mode in force, as the docked bar does
// (panel/selectionBarMotion.js) but from the top edge it hangs from: motes or a pour past that edge, as
// the strip above it (panels.js panelDust), or Transition's grow and quicker shrink. Shown on the
// hidden -> visible edge only. Desktop twin: app/chrome/DockChromeDust.cpp (its bar stays docked there).
import { panelDust } from './panels.js';
import { syncFsTriggers } from './triggers.js';
import { barGrow, barShrink } from '../panel/selectionBarMotion.js';
import { motionMode, motionMs } from '../motion/motionPrefs.js';
import { FOLD_DUST_OUT_MS, FOLD_POURED } from '../motion/control/tips.js';
import { settleSurface } from '../motion/surface/surfaces.js';
import { settleGenie } from '../motion/genie/window.js';

const leaving = new WeakMap();   // overlay → stops its exit where it stands

const still = (panel) => {
  settleSurface(panel);
  settleGenie(panel);
  for (const a of panel.getAnimations?.() ?? []) a.cancel();
};

/** Up, or on its way out: a selection that comes back keeps it rather than replaying the entrance. */
export const fsBarShown = (panel) => panel.style.display !== 'none' && !leaving.has(panel);

// Call with the overlay laid out and filled, on the hidden -> visible edge.
export const fsBarIn = (panel) => {
  const back = leaving.get(panel);
  leaving.delete(panel);
  back?.();
  panel.style.transformOrigin = 'center top';
  if (motionMode() === 'transition') { barGrow(panel); return; }
  panelDust(panel, 'top', false);
  panel.classList.remove('fs-panel-visible');   // panelDust's CSS-slide hand-off: no slide of its own here
};

export const fsBarOut = (panel) => {
  if (!fsBarShown(panel)) return;
  let timer = 0;
  const stop = () => { clearTimeout(timer); still(panel); };
  const gone = () => {
    if (leaving.get(panel) !== stop) return;
    leaving.delete(panel);
    stop();
    panel.style.display = 'none';
    syncFsTriggers();
  };
  leaving.set(panel, stop);
  if (motionMode() === 'transition') {
    const run = barShrink(panel);
    if (run) { run.finished.then(gone, () => {}); return; }
  } else {
    const played = panelDust(panel, 'top', true, undefined, gone);
    if (played === FOLD_POURED) return;
    if (played) { timer = setTimeout(gone, motionMs(FOLD_DUST_OUT_MS)); return; }
  }
  gone();
};

// Fullscreen ending: whatever is in the air goes with it.
export const fsBarSettle = (panel) => {
  const stop = leaving.get(panel);
  leaving.delete(panel);
  (stop ?? still)(panel);
  panel.style.display = 'none';
};
