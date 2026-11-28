// The chat's fullscreen pin (the lock left of the dock arrows): pinned, a docked chat stays beside the canvas;
// unpinned, it leaves the canvas whole and comes in from its edge with the panels (fullscreen/zones.js).
// A float has no edge, so the lock is disabled there. Session-only, as the dock is. Desktop twin: app/chat/ChatFullscreen.
import { subscribe, EVENTS } from '../../eventBus/appBus.js';
import { AUTOHIDE_CLASS } from '../fullscreen/triggers.js';
import { fsEdgeReveal, onFsEdgeReveal } from '../../core/settings/fsReveal.js';

const TITLES = Object.freeze({
  pinned: 'Pinned in fullscreen — click to let it hide until you hover its edge',
  free: 'Hides in fullscreen — hover its edge to bring it in; click to pin it',
  // The disabled reason, the tooltip's "— …" line (utils/keys.js composeControlTitle).
  float: 'A floating chat stays where you put it: dock it to an edge to pin or unpin it',
});

let pinned = true;
export const chatPinned = () => pinned;

// `mode()` is the dock ('left' | 'right' | 'top' | 'bottom' | 'float'); `relayout()` re-announces the
// panel's insets, which an unpinned chat gives back to the canvas.
export const wireChatFsLock = ({ host, btn, mode, relayout = () => {} }) => {
  if (!host || !btn) return () => {};
  const apply = () => {
    const float = mode() === 'float';
    const full = !!document.body?.classList?.contains('fullscreen-mode');
    const reveals = fsEdgeReveal();   // off: no lock, and the chat stays until it is closed
    btn.style.display = reveals ? '' : 'none';
    btn.disabled = float;
    btn.setAttribute('aria-pressed', String(pinned && !float));
    btn.classList.toggle('chat-dock-btn-active', pinned && !float);
    btn.dataset.title = pinned ? TITLES.pinned : TITLES.free;
    if (float) btn.dataset.disabledReason = TITLES.float; else delete btn.dataset.disabledReason;
    const hides = full && reveals && !pinned && !float;
    if (host.classList.contains(AUTOHIDE_CLASS) === hides) return;
    host.classList.toggle(AUTOHIDE_CLASS, hides);
    relayout();
  };
  const onClick = () => {
    if (btn.disabled) return;
    pinned = !pinned;
    apply();
  };
  btn.addEventListener('click', onClick);
  const offs = [subscribe(EVENTS.fullscreenChanged, apply), subscribe(EVENTS.chatLayoutChanged, apply), onFsEdgeReveal(apply)];
  apply();
  return () => { btn.removeEventListener('click', onClick); for (const off of offs) off?.(); };
};
