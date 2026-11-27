// A host's invites to the other tabs of this browser (contract §8): each waits for its tab's answer,
// and a cancel withdraws it at any point — while its offer still gathers too, when the invite made
// after is closed and nothing is sent. Desktop has no tabs; PairController::invite is its code twin.
const withdrawn = () => Object.assign(new Error('the invite was withdrawn'), { code: 'cancelled' });

// `invite()` makes a PendingInvite; `relay` is the TabRelay its offer and answer cross.
export class TabInvites {
  #byTab = new Map();   // tabId -> { inv, access, stop }
  #invite; #relay;

  constructor({ invite, relay }) { this.#invite = invite; this.#relay = relay; }

  async open(tabId, access) {
    let stop;
    const stopped = new Promise((_, reject) => { stop = () => reject(withdrawn()); });
    const entry = { inv: null, access, stop };
    this.#byTab.set(tabId, entry);
    const making = this.#invite();
    try {
      const inv = entry.inv = await Promise.race([making, stopped]);
      inv.access = entry.access;
      const answer = this.#relay.invite(tabId, { code: inv.code, name: this.#relay.name() });
      return await Promise.race([answer.then((a) => inv.accept(a, { tabId })), stopped]);
    } catch (err) {
      if (entry.inv) entry.inv.cancel(); else making.then((inv) => inv.cancel(), () => {});
      throw err;
    } finally { if (this.#byTab.get(tabId) === entry) this.#byTab.delete(tabId); }
  }

  cancel(tabId) { this.#relay.withdraw(tabId); this.#byTab.get(tabId)?.stop(); }

  // The guest access (§6b) an invite still waiting gives its tab.
  setAccess(tabId, access) {
    const t = this.#byTab.get(tabId);
    if (!t) return;
    t.access = access;
    if (t.inv) t.inv.access = access;
  }
}
