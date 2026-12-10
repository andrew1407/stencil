// The header mark's hold: the show it resolves from the accent, the user's own motion mode and the
// face (logoStage.json), and the press-hold that flips the skin it names. Browser twin:
// js/ui/logo/stageTrigger.js heldShow / wireLogoHold.
import { HOLD_MS, effectOf, resolveShow } from '../logo/stageRules.js';
import { wirePressHold } from '../logo/hold.js';
import { pageFace } from '../logo/accents.js';
import { toggleSkin, hasSkinSwitch } from './switch.js';

// The line drawing a page stands in for, as it draws no lines of its own (logoStage.json): Neon, Transition and None
// motion are that same drawing, every other mode (its particle clouds) is Particles.
const SAME_DRAWING = Object.freeze(['neon', 'transition', 'none']);
export const drawingOf = (mode) => (SAME_DRAWING.includes(mode) ? mode : 'particles');

// The stored accent, or under aqua the accent on screen (so the hold turns the skin off), and the
// user's own motion mode and its drawing. null without the pre-paint facades.
export const heldShow = (win = globalThis) => {
  const accent = win.StencilAccent, motion = win.StencilMotion;
  if (!accent || !motion || !win.StencilSkin) return null;
  const root = win.document?.documentElement;
  const custom = root?.style?.getPropertyValue('--accent') || null;
  const shown = win.StencilSkin.aqua?.get?.() ? root?.getAttribute?.('data-accent') : null;
  const mode = motion.stored?.() ?? motion.get();
  return resolveShow(shown || accent.get(), custom, mode, pageFace(root ?? null), drawingOf(mode));
};

// The skin the hold would flip (a name of stageRules.js SKINS), or null; a skin this page has no
// switch for is none.
export const heldSkin = (win = globalThis) => {
  const effect = effectOf(heldShow(win));
  return hasSkinSwitch(effect) ? effect : null;
};

export const wireSkinHold = (wrap, { holdMs = HOLD_MS, win = globalThis } = {}) =>
  wirePressHold(wrap, {
    holdMs,
    onHold: () => {
      const skin = heldSkin(win);
      if (skin) toggleSkin(skin, win);
      return !!skin;
    },
  });
