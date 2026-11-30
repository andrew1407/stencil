// The empty canvas's "＋ Blank image" card arriving when a picture leaves, never on the first paint, in the
// interface's motion: gathered from particles, slid up (Neon with its glow), or grown (Transition).
// Desktop twin: IdleCard::arrive (canvas/overlay/idleCardMotion.cpp).
import { dustEnabled, motionFlow, motionReduced, neonMotion } from '../motionPrefs.js';
import { markIn } from '../surface/marks.js';
import { groupPainter } from '../surface/painters.js';

export const IDLE_GATHER_MS = 520;   // ms, the card's motes landing (desktop IDLE_CARD_GATHER_MS)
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

export const arriveIdleCard = (wrap = globalThis.document?.getElementById?.('idle-create-wrap')) => {
  if (!wrap || motionReduced()) return;
  wrap.classList.remove(...CLASSES);
  const card = wrap.querySelector?.('.idle-create-btn');
  if (dustEnabled() && card && markIn(card, { ms: IDLE_GATHER_MS, painter: groupPainter(card) })) return;
  void wrap.offsetWidth;   // restart the keyframe on a second removal
  wrap.classList.add(flightClass());
  dropOnEnd(wrap);
};
