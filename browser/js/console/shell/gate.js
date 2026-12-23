// CLI mode as the facade sees it: while it is on, a window, the chat, fullscreen, the tooltip
// and every animation or look setting refuse from this one place, so a script cannot open what
// the terminal is covering. Desktop twin: the same list in app/console/ConsoleHost.cpp.
import { publish, EVENTS } from '../../eventBus/appBus.js';

let on = false;

export const cliModeOn = () => on;

export const setCliMode = (next) => {
  if (on === !!next) return on;
  on = !!next;
  publish(EVENTS.cliModeChanged, on);
  return on;
};

export const cliModeGate = (what) => {
  if (on) throw new Error(`stencil: CLI mode is on — ${what} waits until /clioff`);
};

// Each setter or method of `obj` named in `keys` runs `check(key)` before it writes; returns `obj`.
export const gateWrites = (obj, keys, check) => {
  for (const key of keys) {
    const d = Object.getOwnPropertyDescriptor(obj, key);
    const fn = d?.set ?? (typeof d?.value === 'function' ? d.value : null);
    if (!fn) continue;
    const gated = function gatedWrite(...args) { check(key); return fn.apply(this, args); };
    Object.defineProperty(obj, key, d.set ? { ...d, set: gated } : { ...d, value: gated });
  }
  return obj;
};

// The settings keys the gate covers: animation, windows, the look and the voice input.
export const GATED_SETTINGS = Object.freeze([
  'motionMode', 'motionSpeed', 'consoleSpeed', 'drawingAnimations', 'multiWindow', 'syncVisuals', 'notifyChannel',
  'selectionGlow', 'hoverRing', 'focusRing', 'fillColor', 'voiceInputLanguage', 'voiceSilenceMs',
]);
