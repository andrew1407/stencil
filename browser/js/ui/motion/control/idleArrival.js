// The empty canvas's "＋ Blank image" card arriving when a picture leaves, never on the first paint, in the
// interface's motion: gathered from particles, slid up (Sliding), traced in light (Neon), or grown (Transition).
// Desktop twin: IdleCard::arrive (canvas/overlay/idleCardMotion.cpp).
import { dustEnabled, motionFlow, motionReduced, neonMotion } from '../motionPrefs.js';
import { markIn } from '../surface/marks.js';
import { groupPainter } from '../surface/painters.js';
import { neonReveal, windowsOver } from './revealNeon.js';

export const IDLE_GATHER_MS = 520;   // ms, the card's motes landing (desktop IDLE_CARD_GATHER_MS)
export const IDLE_NEON_MS = 520;     // ms, the card's rim traced in (desktop IDLE_CARD_NEON_MS)
// The class each flight wears, by the keyframes it plays (css/animations/overlay/hovers.css).
const FLIGHTS = Object.freeze({ idleCardArrive: 'idle-arriving', idleCardSlide: 'idle-arriving-slide',
  idleCardNeon: 'idle-arriving-neon' });
const CLASSES = Object.values(FLIGHTS);

// animationend drops the class, so a re-render never replays it; one listener per card.
const wired = new WeakSet();
const dropOnEnd = (wrap) => {
  if (wired.has(wrap)) return;
  wired.add(wrap);
  wrap.addEventListener('animationend', (e) => {
    if (FLIGHTS[e.animationName]) wrap.classList.remove(...CLASSES);
  });
};

const flightClass = () => {
  if (neonMotion()) return FLIGHTS.idleCardNeon;
  return motionFlow() === 'slide' ? FLIGHTS.idleCardSlide : FLIGHTS.idleCardArrive;
};

const cardWrap = () => globalThis.document?.getElementById?.('idle-create-wrap') ?? null;
export const HELD_CLASS = 'idle-held';
// While a picture leaves, the card is kept out of sight (css/animations/overlay/hovers.css) for its arrival after.
export const holdIdleCard = (on, wrap = cardWrap()) => { wrap?.classList?.toggle(HELD_CLASS, !!on); };
export const idleCardHeld = (wrap = cardWrap()) => !!wrap?.classList?.contains(HELD_CLASS);

// Under an open window the card arrives in the page alone: a cloud or a light on the page's top layer would play over it.
const covered = (el) => windowsOver(el).length > 0;

export const arriveIdleCard = (wrap = cardWrap()) => {
  if (!wrap) return;
  wrap.classList.remove(HELD_CLASS);
  if (motionReduced()) return;
  wrap.classList.remove(...CLASSES);
  const card = wrap.querySelector?.('.idle-create-btn');
  const onTop = card && !covered(card);
  if (dustEnabled() && onTop && markIn(card, { ms: IDLE_GATHER_MS, painter: groupPainter(card) })) return;
  if (neonMotion() && onTop && neonReveal(card, true, { ms: IDLE_NEON_MS })) return;
  void wrap.offsetWidth;   // restart the keyframe on a second removal
  wrap.classList.add(flightClass());
  dropOnEnd(wrap);
};
