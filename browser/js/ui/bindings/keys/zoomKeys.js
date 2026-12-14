import { createZoomPress, PRESS, PRESS_BIG } from '../viewport/holdZoom.js';

// The zoom keys as the − / + buttons' press: a tap is one click step, a hold zooms on from the keydown
// until its key or a modifier comes up, or the window loses focus. Desktop twin app/drag/zoomKeys.cpp.
const MODIFIERS = new Set(['Alt', 'Shift', 'Control', 'Meta']);
const ALT_SIGN = Object.freeze({ Equal: +1, NumpadAdd: +1, Minus: -1, NumpadSubtract: -1 });

export function wireZoomKeys(app, clock) {
  const zoom = createZoomPress(app.zoomPan, clock);
  let heldCode = null;
  const end = () => {
    if (heldCode === null) return;
    heldCode = null;
    zoom.release();
  };
  const onKeyUp = (e) => { if (heldCode !== null && (e.code === heldCode || MODIFIERS.has(e.key))) end(); };
  document.addEventListener('keyup', onKeyUp);
  window.addEventListener('blur', end);
  return {
    // A keydown toward `sign` (+1 in, −1 out); the OS's auto-repeat adds nothing, and no event is a tap.
    key(e, sign, big = false) {
      if (e?.repeat) return;
      const kind = big ? PRESS_BIG : PRESS;
      if (!e?.code) { zoom.tap(sign, kind); return; }
      heldCode = e.code;
      zoom.press(sign, kind);
    },
    // Alt+= / Alt+− and the numpad's + / −, Shift for the big press; true when it was one of them.
    altPlusMinus(e) {
      if (!e.altKey || e.ctrlKey || e.metaKey) return false;
      const sign = ALT_SIGN[e.code];
      if (!sign) return false;
      e.preventDefault();
      this.key(e, sign, e.shiftKey);
      return true;
    },
    dispose() {
      zoom.stop();
      heldCode = null;
      document.removeEventListener('keyup', onKeyUp);
      window.removeEventListener('blur', end);
    },
  };
}
