// The chrome an enhanced <select> wears: the wrap, the trigger face, the popup <ul> and the
// widest-option width floor. ui/control/customSelect.js drives them; the native element stays the truth.
import { icon } from '../icons.js';
import { escapeHtml } from '../base.js';
import { pinWidestFace } from '../motion/control/fx.js';
import { EVENTS, subscribe } from '../../eventBus/appBus.js';

// The box floors at the WIDEST option's width so a row of selects doesn't reshuffle — a FLOOR,
// not a pin. Capped, so one long server URL can't overrun its row.
const MAX_FIT_PX = 240;

// Faces enhanced inside a window not yet shown, fitted as a window opens: its flight photographs it in that turn,
// before a ResizeObserver reports (user report: the Projects filters jumped wide as the window landed).
const unfitted = new Set();
let watching = false;
const fitOnWindowOpen = (fit) => {
  unfitted.add(fit);
  if (watching || typeof document === 'undefined') return;
  watching = true;
  subscribe(EVENTS.windowOpened, () => { for (const f of [...unfitted]) f(); }, { target: document });
};

// A skin swaps the face's font (vice's heavy lowercase is wider), so every live face measures again when <html>'s
// skin stamp changes (user report: crop and place landscape sized the box differently under vice).
const SKIN_STAMP = 'data-skin';
const refits = new WeakMap();            // wrap → its refit; a removed wrap takes its entry with it
let skinWatch = null;
const refitOnSkin = (wrap, refit) => {
  refits.set(wrap, refit);
  if (skinWatch || typeof MutationObserver !== 'function' || typeof document === 'undefined') return;
  skinWatch = new MutationObserver(() => {
    for (const w of document.querySelectorAll('.cs-dd')) refits.get(w)?.();
  });
  skinWatch.observe(document.documentElement, { attributes: true, attributeFilter: [SKIN_STAMP] });
};

// Selects sharing a data-cs-group (the Edit row's filter and page fit) floor at the widest box of the group, so a
// row of them reads as one set; each label's floor grows by its box's shortfall. Desktop twin: MainWindowToolbarEdit.
const groupFloors = new WeakMap();       // cur → its own widest-option floor, px
export function fitSelectGroup(selectEl) {
  const group = selectEl?.dataset?.csGroup;
  if (!group || typeof document === 'undefined') return;
  const members = [...document.querySelectorAll(`.cs-dd > select[data-cs-group="${group}"]`)]
    .map((s) => ({ wrap: s.parentElement, cur: s.parentElement.querySelector('.cs-cur') }))
    .filter((m) => groupFloors.has(m.cur));
  for (const m of members) m.cur.style.minWidth = `${groupFloors.get(m.cur)}px`;
  const widths = members.map((m) => m.wrap.getBoundingClientRect().width);
  const widest = Math.max(0, ...widths);
  // A member with no layout (a folded toolbar) keeps its own floor: its 0 is no shortfall.
  members.forEach((m, i) => { if (widths[i] > 0) m.cur.style.minWidth = `${groupFloors.get(m.cur) + Math.ceil(widest - widths[i])}px`; });
}

// Whether `options` still read as the `labels` the box was sized to.
const sameLabels = (labels, options) => {
  if (labels?.length !== options.length) return false;
  for (let i = 0; i < labels.length; i++) if (labels[i] !== options[i].textContent) return false;
  return true;
};

export function buildSelectFace(selectEl) {
  const wrap = document.createElement('span');
  wrap.className = 'accent-dd cs-dd';
  selectEl.parentNode.insertBefore(wrap, selectEl);
  wrap.appendChild(selectEl);
  selectEl.classList.add('cs-native');

  const trigger = document.createElement('button');
  trigger.type = 'button';
  trigger.className = 'accent-dd-trigger';
  trigger.setAttribute('aria-haspopup', 'listbox');
  trigger.setAttribute('aria-expanded', 'false');
  // The trigger IS the control now, so it inherits the native select's hover-tooltip
  // attributes, or an enhanced control would go silent.
  if (selectEl.dataset.title) trigger.dataset.title = selectEl.dataset.title;
  for (const k of ['title', 'disabledReason', 'hkTitle'])
    if (selectEl.dataset[k] != null) trigger.dataset[k] = selectEl.dataset[k];
  // …and its enabled state, or a disabled <select> stays invisible here.
  const syncDisabled = () => {
    trigger.disabled = selectEl.disabled;
    trigger.classList.toggle('cs-disabled', selectEl.disabled);
  };
  syncDisabled();
  trigger.innerHTML =
    '<span class="cs-cur-icon" aria-hidden="true"></span>' +
    '<span class="accent-dd-name cs-cur"></span>' +
    `<span class="accent-dd-caret" aria-hidden="true">${icon('chevron-down', { size: 13 })}</span>`;
  const menu = document.createElement('ul');
  menu.className = 'accent-dd-menu';
  menu.setAttribute('role', 'listbox');
  menu.hidden = true;
  wrap.append(trigger, menu);
  const cur = trigger.querySelector('.cs-cur');
  const curIcon = trigger.querySelector('.cs-cur-icon');

  // Keyed on the labels, not their count: a relabel (the page sizes in another unit) widens the box too.
  let fitted = null;
  let unlaid = null;
  const fitToWidestOption = () => {
    if (wrap.isConnected === false) unfitted.delete(fitToWidestOption);
    const { options } = selectEl;
    if (!options.length || sameLabels(fitted, options)) return;
    const labels = Array.from(options, (o) => o.textContent);
    // Every label at once, a line each: the face is as wide as its widest line, one layout for the lot.
    const faces = [labels.map(escapeHtml).join('<br>')];
    // Only a measurement that MEANT something counts as done: a select enhanced inside a
    // window that is still display:none measures zero, and must fit again once it is up.
    const floor = pinWidestFace(cur, faces, { force: true, prop: 'minWidth', max: MAX_FIT_PX });
    if (floor > 0) {
      fitted = labels;
      if (selectEl.dataset.csGroup && !groupFloors.has(cur)) {
        // pinWidestFace re-pins its own floor once the fonts land (queued first, so it runs first): the group follows.
        document.fonts?.ready?.then?.(() => { groupFloors.set(cur, parseFloat(cur.style.minWidth) || floor); fitSelectGroup(selectEl); });
      }
      groupFloors.set(cur, floor);
      fitSelectGroup(selectEl);
      unfitted.delete(fitToWidestOption);
      unlaid?.disconnect();
      unlaid = null;
      return;
    }
    // …on its first layout, before that frame paints: waiting for a sync, the box opened at its
    // value's width and jumped wide on the first open of its list (user report).
    if (wrap.isConnected !== false) fitOnWindowOpen(fitToWidestOption);
    if (!unlaid && typeof ResizeObserver === 'function') {
      unlaid = new ResizeObserver(fitToWidestOption);
      unlaid.observe(wrap);
    }
  };

  refitOnSkin(wrap, () => { fitted = null; fitToWidestOption(); });

  // A box not laid out yet is fitted by its observer when it is: measuring it on each set forced a style pass.
  const fitUnlessWaiting = () => { if (!unlaid) fitToWidestOption(); };

  return { wrap, trigger, menu, cur, curIcon, syncDisabled, fitToWidestOption: fitUnlessWaiting };
}
