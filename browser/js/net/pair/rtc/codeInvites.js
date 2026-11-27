// A host's open code invites (contracts/pair/pair-contract.md §8, Invites): each holds a place among
// caps.maxGuests from when its offer begins to gather, is spent by the answer that decodes, and is withdrawn
// unanswered after `ttl` ms. Desktop twin: desktop/src/app/pair/PairControllerInvites.cpp.
import PAIR from '../../../../../common/config/pair.json' with { type: 'json' };
import { inviteHandle } from './inviteHandle.js';

// hooks: hosting() — the session hosts and is live; guestLinks() — its guests' links, welcomed or awaiting their
// hello; make() — a new invite's offer; admit(inv, link, verification, access); changed().
export class CodeInvites {
  #hooks;
  #open = new Map();   // invite -> its expiry timer
  #making = 0;         // offers still gathering, each already holding its place
  ttl = PAIR.timing.inviteTtlMs;

  constructor(hooks) { this.#hooks = hooks; }

  // §8: open invites, offers gathering and guests' links together stay within caps.maxGuests.
  get room() { return Math.max(0, PAIR.caps.maxGuests - this.#making - this.#open.size - this.#hooks.guestLinks()); }

  async open() {
    if (!this.room) throw new Error(`up to ${PAIR.caps.maxGuests} guests at once`);
    this.#making += 1;
    let inv;
    try { inv = await this.#hooks.make(); } finally { this.#making -= 1; }
    // A leave while it gathered: the offer is closed, not kept for its ten minutes.
    if (!this.#hooks.hosting()) { inv.cancel(); throw new Error('the pairing ended'); }
    let expired = false;
    const withdraw = () => { clearTimeout(this.#open.get(inv)); this.#open.delete(inv); };
    const timer = setTimeout(() => {
      if (!this.#open.has(inv)) return;
      withdraw();
      inv.cancel();
      expired = true;
      this.#hooks.changed();
    }, this.ttl);
    timer.unref?.();
    this.#open.set(inv, timer);
    return inviteHandle(inv, {
      expired: () => expired, withdraw, changed: () => this.#hooks.changed(),
      admit: (link, verification, access) => this.#hooks.admit(inv, link, verification, access),
    });
  }

  // The pairing ended: every open invite's offer closed.
  clear() {
    for (const [inv, timer] of this.#open) { clearTimeout(timer); inv.cancel(); }
    this.#open.clear();
  }
}
