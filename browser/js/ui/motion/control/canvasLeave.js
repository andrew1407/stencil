// The emptied editor's picture leaving in the motion mode (Sliding pours it, Transition wipes it, particles dust
// it), then the canvas settling empty. Taken at the clear, it may play later: after the selected-line bar's space
// has shut, so the page under it is still (user report: the dust was cut where the space closed under it).
import { slideCanvasAway } from './canvasSlide.js';
import { ghostOut } from '../dust/canvasDustDraw.js';
import { GHOST_MS } from '../dust/canvasDustGrid.js';
import { flashLanding } from '../enterLeave.js';
import { motionMs } from '../motionPrefs.js';
import { arriveIdleCard } from './idleArrival.js';

export const HOLDING_CLASS = 'canvas-holding';
// The newest leave per editor owns the canvas: an older one still waiting plays nothing.
const turns = new WeakMap();

const copyOf = (layer) => {
  try {
    const c = document.createElement('canvas');
    Object.assign(c, { width: layer.width, height: layer.height });
    c.getContext('2d')?.drawImage(layer, 0, 0);
    return c;
  } catch { return null; }
};
// A full-size copy per layer is given back at once, not at GC: a mobile browser caps the canvas memory of a page.
const free = (shots) => { for (const c of shots ?? []) if (c) Object.assign(c, { width: 0, height: 0 }); };

// `settle()` empties the canvas once the picture is on its way. With `after` the exit waits for it, the card held out
// of sight, and with `keep` a repaint meanwhile is painted back from copies taken now; a picture landed by then wins.
export const takeCanvasLeave = (app, hadPicture, settle, { after = null, keep = true } = {}) => {
  const layers = app.renderer?.layers?.() ?? [app.canvas];
  const waits = hadPicture && !!after;
  const shots = waits && keep && typeof document !== 'undefined' ? layers.map(copyOf) : null;
  const vp = () => app.canvas?.closest?.('.canvas-viewport') || app.canvas?.parentElement || null;   // as canvasDustGrid.js
  const play = () => {
    vp()?.classList.remove(HOLDING_CLASS);
    layers.forEach((l, i) => {
      const g = shots?.[i] && l.getContext?.('2d');
      if (g) { g.clearRect(0, 0, l.width, l.height); g.drawImage(shots[i], 0, 0); }
    });
    free(shots);
    const slid = hadPicture && slideCanvasAway(app.canvas);
    const dusted = app.ctx && hadPicture && !slid && ghostOut(app.canvas, { layers }) && !!vp();
    if (dusted) flashLanding(vp(), 'canvas-clearing', GHOST_MS);
    settle();
    // The card was out of sight (held, or under the dust): it arrives as it shows, not unseen at the clear.
    const arrive = () => { if (turns.get(app) === turn && !app.image) arriveIdleCard(); };
    if (dusted) setTimeout(arrive, motionMs(GHOST_MS));
    else if (waits) arrive();
  };
  let turn = null;
  return () => {
    turn = {};
    turns.set(app, turn);
    if (!waits) { play(); return; }
    vp()?.classList.add(HOLDING_CLASS);
    const go = () => {
      if (turns.get(app) === turn && !app.image) { play(); return; }
      if (turns.get(app) === turn) vp()?.classList.remove(HOLDING_CLASS);
      free(shots);
    };
    after.then(go, go);
  };
};
