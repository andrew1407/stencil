// The Host tab's code invites: one card per guest, as many as the guest cap leaves room for. A
// waiting card takes the answer (Let in, copy again, cancel); a spent invite whose connection failed,
// or one that expired unanswered, offers a new invite for the same guest (contract §8 Invites).
// Desktop twin: dialogs/pair/host/PairInviteCards.cpp.
import { icon } from '../icons.js';
import { notify } from '../../utils.js';
import { opensSoftKeyboard } from '../../utils/dom.js';
import { copyCode, pasteText } from './copyText.js';
import { busyWhile, gate, enterPresses } from './busy.js';
import { showRow, removeRow, GUEST_ROW, leaveHoldMs } from './motion.js';
import { accessSelect, enhanceAccess } from './host/access.js';
import { newGuestAccess } from '../../core/settings/pairAccess.js';

const card = (n) => `
                    <div class="pair-invite" data-invite="${n}" data-state="waiting" style="display:none">
                        <p class="pair-invite-note" style="display:none"></p>
                        <input type="text" class="pair-field pair-code pair-answer" placeholder="Paste the guest's answer code" aria-label="The guest's answer code" autocomplete="off" spellcheck="false">
                        <input type="text" class="pair-field pair-code pair-code-out" readonly hidden aria-label="Invite code">
                        <div class="pair-actions">
                            <button class="btn-icon-text" data-act="accept" data-title="Let this guest in">${icon('check', { size: 14 })}<span>Let in</span></button>
                            <button class="btn-icon-text" data-act="paste" data-title="Paste the guest's answer code from the clipboard" aria-label="Paste answer code">${icon('paste', { size: 14 })}<span>Paste</span></button>
                            <button class="btn-icon-text" data-act="renew" hidden data-title="Make a fresh invite for this guest and copy it">${icon('refresh', { size: 14 })}<span>New invite</span></button>
                            <button class="btn-icon-text" data-act="copy" data-title="Copy this invite code again" aria-label="Copy invite code">${icon('copy', { size: 14 })}<span>Copy invite code</span></button>
                            ${accessSelect(newGuestAccess(), 'data-invite-access')}
                            <button class="btn-icon-text danger" data-act="cancel" data-title="Cancel this invite" aria-label="Cancel invite">${icon('x', { size: 14 })}<span>Cancel</span></button>
                        </div>
                    </div>`;
export const FINISH_FIRST = 'Finish the open invite first: let its guest in or cancel it';
const EMPTY = '<div class="pair-empty" style="display:none">Make an invite, send it, then paste the guest\'s answer here.</div>';

// Let in waits for an answer to let in, saying so (desktop PairDialogRoles gate).
const gateLetIn = (it) => gate(it.el.querySelector('[data-act="accept"]'),
  !it.el.querySelector('.pair-answer').value.trim(), "Paste the guest's answer first");

// A card is `waiting` for its answer, or `failed` / `expired`, when only a new invite helps.
const show = (it, state, note = '', animate = false) => {
  const q = (sel) => it.el.querySelector(sel);
  const waiting = state === 'waiting';
  it.state = state;
  it.el.dataset.state = state;
  if (note) q('.pair-invite-note').textContent = note;
  showRow(q('.pair-invite-note'), !waiting, animate, 'block', GUEST_ROW);
  showRow(q('.pair-answer'), waiting, animate, 'block', GUEST_ROW);
  if (!waiting) q('.pair-code-out').hidden = true;
  q('[data-act="accept"]').hidden = !waiting;
  q('[data-act="paste"]').hidden = !waiting;
  if (waiting) gateLetIn(it);
  q('[data-act="copy"]').hidden = !waiting;
  q('[data-act="renew"]').hidden = waiting;
};

// The empty line stands in for the cards: it leaves as the first arrives, and forms as the last goes.
const emptyLine = (list, cards, animate) => {
  const empty = list.querySelector(':scope > .pair-empty:not(.leaving)');
  if (cards) { removeRow(empty, animate, GUEST_ROW); return; }
  if (empty) return;
  list.insertAdjacentHTML('beforeend', EMPTY);
  showRow(list.lastElementChild, true, animate, 'block', GUEST_ROW);
};

// The card's guest let in: the card goes once in; a bad paste keeps it, a spent invite says why.
const letIn = (it, btn, gone, changed) => busyWhile(btn, async () => {
  try {
    await it.inv.accept(it.el.querySelector('.pair-answer').value);
    gone();   // the guest's joined toast is the pairing's own (peers.js wireNotices)
  } catch (err) {
    if (!it.inv.spent) { notify(`That answer didn't work — ${err.message}`, 'fail'); return; }
    show(it, 'failed', `The guest couldn't connect — ${err.message}`, true);
    changed();
  }
});

// Typing or pasting an answer frees its Let in; Enter in it presses Let in, as a click would.
const wireAnswers = (list, invites) => {
  list.addEventListener('input', (e) => {
    const it = invites.get(Number(e.target.closest?.('[data-invite]')?.dataset.invite));
    if (it && e.target.matches?.('.pair-answer')) gateLetIn(it);
  });
  // The guest gets what its card says once welcomed (contract §6b): a change before then still counts.
  list.addEventListener('change', (e) => {
    const it = invites.get(Number(e.target.closest?.('[data-invite]')?.dataset.invite));
    if (it?.inv && e.target.matches?.('select[data-invite-access]')) { it.inv.access = e.target.value; it.chosen = true; }
  });
  enterPresses(list, (field) => field.closest('.pair-invite')?.querySelector('[data-act="accept"]'), '.pair-answer');
  list.addEventListener('click', async (e) => {
    const btn = e.target.closest?.('[data-act="paste"]');
    if (!btn) return;
    const why = await pasteText(btn.closest('[data-invite]')?.querySelector('.pair-answer'));
    if (why) notify(why, 'fail');
  });
};

// A waiting card the user left alone takes the default now in force (Visuals & settings).
const followDefault = (invites) => {
  for (const it of invites.values()) {
    if (it.chosen || it.state !== 'waiting' || !it.inv) continue;
    it.inv.access = it.el.querySelector('select[data-invite-access]').value = newGuestAccess();
  }
};

// `changed` re-renders the tab: a card's coming or going moves the guest cap's room.
export const wireInvites = (ctl, list, changed) => {
  const invites = new Map();   // card number -> { inv, el, state }
  let made = 0;
  let minting = false;   // an invite gathering its addresses: the next waits for it
  // One invite at a time: the next waits until this one's guest is in, or it is cancelled or spent.
  const isOpen = () => minting || [...invites.values()].some((it) => it.state === 'waiting');
  let pouring = 0;   // cards holding their slots: the empty line waits for them, re-renders included
  const syncEmpty = (animate) => { if (invites.size || !pouring) emptyLine(list, invites.size, animate); };
  const drop = (n, animate = true) => {
    const it = invites.get(n);
    if (!it) return;
    invites.delete(n);
    // The empty line forms as the card's held slot starts to fold, the two sliding together (desktop syncGuests):
    // formed at once the window grew under the picture, and waiting for the slot to shut left a gap (user reports).
    removeRow(it.el, animate, GUEST_ROW);
    const hold = animate ? leaveHoldMs(GUEST_ROW) : 0;
    if (hold) { pouring += 1; setTimeout(() => { pouring -= 1; syncEmpty(true); }, hold); }
    else syncEmpty(animate);
    changed();
  };

  // A fresh invite into card `n` (a new card when there is none): its code copied, the answer focused.
  const issue = async (n) => {
    minting = true;
    changed();
    try {
      const inv = await ctl.invite();
      let it = invites.get(n);
      if (!it) {
        list.insertAdjacentHTML('beforeend', card(n));
        it = { el: list.lastElementChild };
        invites.set(n, it);
        show(it, 'waiting');
        enhanceAccess(it.el);
        showRow(it.el, true, true, 'block', GUEST_ROW);
        syncEmpty(true);
      } else show(it, 'waiting', '', true);
      (it.inv = inv).access = it.el.querySelector('select[data-invite-access]').value;   // a renewed card keeps its choice
      it.el.querySelector('.pair-code-out').value = inv.code;
      it.el.querySelector('.pair-answer').value = '';
      changed();
      if (await copyCode(inv.code, it.el.querySelector('.pair-code-out'))) notify('Invite code copied — send it to the other Stencil', 'ok');
      const answer = it.el.querySelector('.pair-answer');
      if (!opensSoftKeyboard(answer)) answer.focus();
    } catch (err) { notify(`Couldn't make an invite — ${err.message}`, 'fail'); } finally { minting = false; changed(); }
  };

  wireAnswers(list, invites);
  list.addEventListener('click', async (e) => {
    const btn = e.target.closest('[data-act]:not([data-act="paste"])');   // Paste is wireAnswers'
    const n = Number(btn?.closest('[data-invite]')?.dataset.invite);
    const it = invites.get(n);
    if (!it) return;
    const act = btn.dataset.act;
    if (act === 'cancel') { it.inv.cancel(); drop(n); return; }
    if (act === 'renew') { await busyWhile(btn, () => issue(n)); return; }
    if (act === 'copy') { await copyCode(it.inv.code, it.el.querySelector('.pair-code-out')); return; }
    await letIn(it, btn, () => drop(n), changed);
  });

  return {
    add: () => issue(++made), followDefault: () => followDefault(invites),
    get open() { return isOpen(); },
    // An ended pairing has cancelled its invites already (controller #ended): only the cards go.
    render: (hosting, animate = false) => {
      if (!hosting) {
        for (const it of invites.values()) removeRow(it.el, animate, GUEST_ROW);
        invites.clear();
      }
      for (const it of invites.values()) if (it.state === 'waiting' && it.inv.expired) show(it, 'expired', 'This invite expired — make a new one', animate);
      for (const it of invites.values()) gate(it.el.querySelector('[data-act="renew"]'), isOpen(), FINISH_FIRST);
      syncEmpty(animate);
    },
    reset: () => {
      for (const { inv, el } of invites.values()) { inv.cancel(); el.remove(); }
      invites.clear();
      syncEmpty(false);
    },
  };
};
