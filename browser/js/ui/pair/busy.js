// A pairing button while its work runs: the app's busy look (`.is-loading`, its icon spinning,
// css/animations/keyframes.css) and no second click, put back however the work ends; and a control
// greyed out with why; Enter in a code field presses its button. Used by the Host tab, its invite cards,
// and the Join tab.
import { composeControlTitle } from '../../utils/keys.js';

export const busyWhile = async (btn, work) => {
  if (!btn || btn.classList.contains('is-loading')) return undefined;
  const wasDisabled = btn.disabled;
  btn.classList.add('is-loading');
  btn.disabled = true;
  try { return await work(); } finally {
    btn.classList.remove('is-loading');
    btn.disabled = wasDisabled;
  }
};

// Disabled with its reason as the tooltip's warning line, recomposed here as the toolbar's sweep does.
export const gate = (el, off, reason) => {
  if (!el) return;
  el.disabled = !!off;
  el.dataset.disabledReason = reason;
  el.dataset.tip = composeControlTitle(el, false, null);
};

// Enter in `field` (or any field under it matching `match`) presses the button `buttonFor` names, as a
// click would: never a greyed or hidden one. Desktop twin: QLineEdit::returnPressed on the same fields.
export const enterPresses = (field, buttonFor, match = null) => {
  field?.addEventListener('keydown', (e) => {
    if (e.key !== 'Enter' || e.isComposing || (match && !e.target.matches?.(match))) return;
    const btn = buttonFor(e.target);
    if (!btn || btn.disabled || btn.hidden) return;
    e.preventDefault();
    btn.click();
  });
};
