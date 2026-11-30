import { StencilElement, hostTag, define } from '../base.js';
import { icon } from '../icons.js';
import { motionFlow, motionMs } from '../motion/motionPrefs.js';
import { retargetDust } from '../motion/surface/tiles.js';
import { dockAwayPoint, SURFACE_MENU_IN_MS } from '../motion/surface/motion.js';
import { surfaceIn, surfaceOut } from '../motion/surface/surfaces.js';
import { genieAway, genieIn, GENIE_HOLD_CLASS, MENU_GENIE_MS } from '../motion/genie/window.js';
import { attachToastGlow } from '../dust/toastGlow.js';
import { STAGE } from '../logo/stageRules.js';
import SVG_ART from '../../../../common/config/svgArt.json' with { type: 'json' };
import { notifyChannel } from '../../core/settings/notifyChannel.js';
import { ToastSink, SystemSink, pickSink } from './notifySinks.js';
// The bottom-left notification stack; utils.js `notify()` delegates here and the stored channel
// picks the sink: toast(), each message its own .notify-toast child, newest at the bottom, or
// the browser's own notifications (notifySinks.js).

// Failures linger longer; clickable toasts (an action rides on them) longer still.
const FAIL_HIDE_MS = 3200;
const OK_HIDE_MS = 2400;
const CLICKABLE_HIDE_MS = 6000;
// Matches notifyLeave in css/animations/overlay/overlays.css.
const LEAVE_ANIM_MS = 260;
// 2x the shared menu clock: a passing notice can afford to drift.
const ENTER_DUST_MS = SURFACE_MENU_IN_MS * 2;   // 680
// Shorter than the entrance: a departure has nothing left to look at, and a longer one
// left the final grains crawling after the toast was gone.
const LEAVE_DUST_MS = 420;
// Desktop parity: Notifications::MAX_VISIBLE in desktop/src/support/notify/Notifications.cpp.
export const MAX_VISIBLE = 3;

// A whitespace-free run (a filename, a URL) longer than `max` gets a middle ellipsis.
export const squeezeLongTokens = (msg, max = 48) =>
  String(msg ?? '').split(/(\s+)/).map((tok) => {
    if (/\s/.test(tok) || tok.length <= max) return tok;
    const keep = Math.floor((max - 1) / 2);
    return tok.slice(0, keep) + '…' + tok.slice(-keep);
  }).join('');

// A left-docked chat owns everything left of --chat-inset-left (panel.js updateNotifyInset).
const freeLeft = () => {
  try { return parseFloat(getComputedStyle(document.body).getPropertyValue('--chat-inset-left')) || 0; }
  catch { return 0; }
};

// Past the free area's left edge at the toast's own height, and only 0.15 toast-widths past it
// (not dockAwayPoint's 1.2) — desktop twin: Notifications.cpp.
const TOAST_REACH = 0.15;
const toastDustPoint = (toast) => {
  const r = toast.getBoundingClientRect?.();
  if (!r || !(r.width > 0)) return dockAwayPoint(r, 'left');
  return { x: freeLeft() - r.width * TOAST_REACH, y: r.top + r.height / 2 };
};
// The free area's left edge Sliding pours the toast through (Transition slides along it, hovers.css notifySlide*):
// its mouth is 80% of the toast's height, not a list row's 16px, through which a toast read as appearing from nothing.
const TOAST_MOUTH = 0.8;
const toastEdge = (toast) => {
  const r = toast.getBoundingClientRect?.();
  return r && r.height > 0
    ? { left: freeLeft() + 1, top: r.top + r.height * (1 - TOAST_MOUTH) / 2, width: 2, height: r.height * TOAST_MOUTH }
    : null;
};
// Landed, a toast stays held, or its CSS entrance (notifySlideIn) replays on the spot; a show's notice has none, and its shine runs.
const pourIn = (toast, shine) => motionFlow() === 'slide' && genieIn(toast, toastEdge(toast),
  { ms: MENU_GENIE_MS, landed: shine ? () => toast.classList.remove(GENIE_HOLD_CLASS) : null });
const pourOut = (toast) => motionFlow() === 'slide' && genieAway(toast, toastEdge(toast), { ms: MENU_GENIE_MS });

// No curve override: one timing function drives travel and alpha, and the default ease-out is
// the only shape with no tail. Near-zero stagger: at toast size a wave leaves stragglers.
const TOAST_LEAVE_STAGGER = 0.12;

// The cloud stays on the free side of the edge: clipped there, motes pour out from behind
// the panel instead of across the composer. Relative to the host's box, so re-applied on move.
const clipDustToFree = (toast) => {
  const host = toast?.__dustHost;
  const edge = freeLeft();
  if (!host?.style || !(edge > 0) || !toast.getBoundingClientRect) return;
  const r = toast.getBoundingClientRect();
  host.style.clipPath = `inset(-4000px -4000px -4000px ${Math.round(edge - r.left)}px)`;
};

export class StencilNotifications extends StencilElement {
  static inner() { return ''; }
  static template() { return hostTag('stencil-notifications', 'id="notify-balloon"', StencilNotifications.inner()); }

  #sinks = null;
  notify(msg, type = 'ok', opts = {}) {
    this.#sinks ??= Object.freeze({ toast: new ToastSink(this), system: new SystemSink() });
    if (!pickSink(notifyChannel(), this.#sinks).show(msg, type, opts)) this.toast(msg, type, opts);
  }

  // `onClick` makes the toast an affordance (longer linger). `key` marks a running status: a
  // new one with the same key replaces its predecessor instead of stacking. `shine` is a logo
  // show's own notice: the egg on gold, with the golden shining around it.
  toast(msg, type = 'ok', { onClick = null, key = null, shine = false } = {}) {
    msg = squeezeLongTokens(msg);
    // Coalesce first: an identical clickless message restarts its timer, no replayed entrance.
    if (!onClick) {
      const dup = this.#live().find((el) =>
        el.classList.contains(`notify-${type}`)
        && el.classList.contains('notify-shine') === !!shine
        && !el.classList.contains('notify-clickable')
        && el.querySelector('.notify-text')?.textContent === msg);
      if (dup) {
        clearTimeout(dup._hideTimer);
        dup._hideTimer = setTimeout(() => this.#dismiss(dup),
          type === 'fail' ? FAIL_HIDE_MS : OK_HIDE_MS);
        return;
      }
    }
    // Replaced outright: the exit animation would keep the old toast beside the new one.
    if (key) for (const el of this.#live()) {
      if (el.dataset.notifyKey !== key) continue;
      clearTimeout(el._hideTimer);
      el.remove();
    }
    // Cap before adding; only toasts still standing count.
    const live = this.#live();
    for (let i = 0; i < live.length + 1 - MAX_VISIBLE; i++) this.#dismiss(live[i]);

    const toast = document.createElement('div');
    toast.className = `notify-toast notify-${type}${onClick ? ' notify-clickable' : ''}${shine ? ' notify-shine' : ''}`;
    toast.setAttribute('role', 'status');
    if (key) toast.dataset.notifyKey = key;
    toast.innerHTML = '<span class="notify-icon"></span><span class="notify-text"></span>';
    toast.querySelector('.notify-icon').innerHTML = shine
      ? SVG_ART.secretEgg.replaceAll('%1', '14').replaceAll('%2', '18').replaceAll('%3', STAGE.toastInk)
      : icon(type === 'fail' ? 'x' : (type === 'info' ? 'info' : 'check'), { size: 16 });
    // A show's notice is gold, whatever the accent — the aura around it is what carries the colour.
    if (shine) {
      toast.style.background = STAGE.toastGold;
      toast.style.color = STAGE.toastInk;
    }
    toast.querySelector('.notify-text').textContent = msg;
    if (onClick) {
      toast.addEventListener('click', () => {
        // Dismiss first: the handler may open a dialog, and the toast must not outlive it.
        this.#dismiss(toast);
        onClick();
      }, { once: true });
    }
    this.appendChild(toast);
    // A new row bumps every sibling still flying; drag their clouds along.
    for (const el of this.children) if (el !== toast) { retargetDust(el); clipDustToFree(el); }
    if (!surfaceIn(toast, toastDustPoint(toast), { ms: ENTER_DUST_MS })) pourIn(toast, shine);
    if (shine) toast._glowStop = attachToastGlow(toast);
    clipDustToFree(toast);
    toast._hideTimer = setTimeout(() => this.#dismiss(toast),
      onClick ? CLICKABLE_HIDE_MS : (type === 'fail' ? FAIL_HIDE_MS : OK_HIDE_MS));
  }

  // Oldest first (DOM order is insertion order); the ones already leaving are filtered out.
  #live() {
    return [...this.children].filter((el) => !el.classList.contains('notify-leaving'));
  }

  // Idempotent: a toast retired early by the cap still has its auto-hide timer pending.
  #dismiss(toast) {
    if (!toast?.classList || toast.classList.contains('notify-leaving')) return;
    clearTimeout(toast._hideTimer);
    // .notify-leaving gives the exit its own motion instead of the entrance backwards.
    toast.classList.add('notify-leaving');
    toast.classList.remove('notify-clickable', GENIE_HOLD_CLASS);   // a pour's hold would still the exit a mode picked since plays
    if (!surfaceOut(toast, toastDustPoint(toast), { ms: LEAVE_DUST_MS, delayScale: TOAST_LEAVE_STAGGER })
        && pourOut(toast)) toast.style.visibility = 'hidden';   // the poured picture is the toast now
    clipDustToFree(toast);
    setTimeout(() => {
      // The halo rides the exit out with the pill, so it leaves when the pill does.
      toast._glowStop?.();
      toast.remove();
      // Removing a row shrinks the column too.
      for (const el of this.children) { retargetDust(el); clipDustToFree(el); }
    }, motionMs(LEAVE_ANIM_MS));
  }
}
define('stencil-notifications', StencilNotifications);
