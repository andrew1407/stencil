// A guest's local projects that stand for its host's (contract §7): held in memory for the
// pairing's life only, since a pair address is never saved. The list merges each with its host
// row, a reopen switches to it instead of copying, and its edits keep reaching the host.
import { isPairAddress } from '../../core/connection/urlRules.js';
import { dropHostProject } from './guestEnd.js';

// What a guest is told where only the host may replace or remove (desktop app/pair/PairTarget.hpp HOST_OWNS).
export const HOST_OWNS = 'Only the host can replace or remove the host\'s image';

// A guest's stand-in for its host's project, or the host's project its editor shows (`active`): only the host removes it.
export const hostOwned = (app, id, active) => {
  const p = app.pairing;
  if (!p || p.state.role !== 'guest') return false;
  return p.links.hosts(id) || (active && !!app.remoteLink?.address && app.remoteLink.address === p.state.address);
};

export class PairLinks {
  #session; #byLocal = new Map();   // String(local id) -> { id, address, remoteId, own }, `id` as the store keeps it

  constructor(session) { this.#session = session; }

  #live(address) {
    const s = this.#session();
    return s?.role === 'guest' && s.active && !!address && s.address === address;
  }

  // A local project now stands for the host's `link.remoteId`; any other link is ignored. `own`: the
  // guest's own project it saved there, which outlives the pairing; a later note keeps that.
  note(localId, link, { own = false } = {}) {
    if (localId == null || !link || !isPairAddress(link.address) || !this.#live(link.address)) return;
    for (const [id, l] of this.#byLocal) if (l.remoteId === String(link.remoteId) && id !== String(localId)) this.#byLocal.delete(id);
    const was = this.#byLocal.get(String(localId));
    const mine = own || (was?.own && was.remoteId === String(link.remoteId));
    this.#byLocal.set(String(localId), { id: localId, address: link.address, remoteId: String(link.remoteId), own: !!mine });
  }

  forget(localId) { if (localId != null) this.#byLocal.delete(String(localId)); }
  // As guest: the host stopped sharing `remoteId` (its `deleted` event); true when the address is the pairing's.
  gone(app, address, remoteId) { return dropHostProject(app, this, address, remoteId); }

  isOwn(localId) { return localId != null && !!this.#byLocal.get(String(localId))?.own; }
  // A local id standing for one of the live host's projects, not the guest's own: the host's to remove.
  hosts(localId) { return !!this.linkOf(localId) && !this.isOwn(localId); }
  // The local ids that only stood for the host's projects: a pairing's end deletes them (contract §7).
  standIns() { return [...this.#byLocal.values()].filter((l) => !l.own).map((l) => l.id); }

  linkOf(localId) {
    const l = this.#byLocal.get(String(localId));
    return l && this.#live(l.address) ? { address: l.address, remoteId: l.remoteId, version: 0 } : null;
  }

  localOf(address, remoteId) {
    if (!this.#live(address)) return null;
    for (const l of this.#byLocal.values()) if (l.address === address && l.remoteId === String(remoteId)) return l.id;
    return null;
  }

  // A stored meta as the list shows it: linked to its host row while the pairing lasts.
  withLink(meta) {
    const l = meta && !meta.address ? this.linkOf(meta.id) : null;
    return l ? { ...meta, address: l.address, remoteId: l.remoteId } : meta;
  }

  clear() { this.#byLocal.clear(); }
}
