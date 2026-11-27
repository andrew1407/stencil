// Following the host's editor (contract §6a): the host shares what its editor opens and leads every
// guest there, or to an empty editor; a guest opens what it is led to, asking once first when it
// joined with work of its own open. Desktop twin: desktop/src/app/pair/PairFollow.cpp.
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };
import { charCount, cleanName } from './deviceName.js';

const KEY = 'stencil_pair_follow';

// A focus event is data: an id of at most `caps.maxIdChars`, or null, and a name of at most
// `caps.maxProjectNameChars`; anything else is dropped.
export const focusOf = (e) => {
  const id = e.projectId;
  if (id !== null && !(typeof id === 'string' && id.length > 0 && charCount(id) <= PAIR.caps.maxIdChars)) return null;
  const name = typeof e.name === 'string' ? cleanName(e.name, PAIR.caps.maxProjectNameChars) : '';
  return { projectId: id, name: id === null ? '' : name };
};

// On unless the user turned it off; a storage that throws reads as the default.
export const readFollow = (storage = globalThis.localStorage) => {
  try { return storage?.getItem(KEY) !== '0'; } catch { return true; }
};
export const writeFollow = (on, storage = globalThis.localStorage) => {
  try { storage?.setItem(KEY, on ? '1' : '0'); } catch { /* private mode */ }
};

export class PairFollow {
  #hooks; #storage;
  #seq = 0;            // a newer lead or follow supersedes one still waiting on an answer
  #asked = false;      // a guest asks at most once per pairing, on the first lead
  #asking = false;     // the one question is on screen
  #pending = null;     // a lead that came while the guest was still joining, or under the question
  #opening = false;    // an open in flight: a newer lead waits for it, the newest one only
  #queued = null;
  #leadTimer = null;

  constructor(hooks, { storage } = {}) {
    this.#hooks = hooks;
    this.#storage = storage;
  }

  get on() { return readFollow(this.#storage); }
  set on(v) { writeFollow(!!v, this.#storage); this.lead(); }

  // As host: tell the guests what the editor shows. `share` false (after an unshare) never
  // re-shares the open project; it leads to an empty editor instead.
  lead({ share = true } = {}) {
    clearTimeout(this.#leadTimer);
    // The next task: a new image's bytes and size land just after its project is reported.
    this.#leadTimer = setTimeout(() => { this.#leadTimer = null; this.#lead(share); }, 0);
  }

  async #lead(share) {
    const s = this.#hooks.session();
    if (s?.role !== 'host' || !s.active) return;
    if (!this.on) return s.focus(null);
    const seq = ++this.#seq;
    const id = this.#hooks.activeId();
    if (id != null && share && !s.store?.has(String(id))) await this.#hooks.share(String(id));
    if (seq !== this.#seq) return;
    const shared = id != null && s.store?.has(String(id));
    s.focus(shared ? { projectId: String(id), name: this.#hooks.projectName(String(id)) } : { projectId: null, name: '' });
  }

  // As guest: the host's editor moved to `f.projectId` (null: to an empty editor).
  async follow(f) {
    const s = this.#hooks.session();
    if (s?.role !== 'guest') return;
    // Parked while it joins, and while the one question stands: nothing opens under an open prompt.
    if (s.status !== 'joined' || this.#asking) { this.#pending = f; return; }
    if (this.#opening) { this.#queued = f; return; }
    const seq = ++this.#seq;
    const linked = this.#hooks.linkedTo(s.address);
    // An empty editor on the host replaces nothing here, so it never spends the one question.
    if (f.projectId == null) { if (linked != null) this.#hooks.clear(); return; }
    const first = !this.#asked;
    this.#asked = true;
    if (linked === f.projectId) return;
    if (first && linked == null && this.#hooks.hasWork()) {
      const name = f.name || 'a project';
      this.#asking = true;
      const yes = await this.#hooks.confirm(`“${s.peerName || 'The host'}” is editing “${name}”. Open it here?`,
        { title: 'Follow the host', confirmLabel: 'Open', confirmIcon: 'folder', cancelLabel: 'Keep mine', fromAbove: true });
      if (seq !== this.#seq) return;   // the pairing ended under the question
      this.#asking = false;
      const later = this.#pending;
      this.#pending = null;
      if (!yes) return;
      if (later) return this.follow(later);   // the host moved on meanwhile: the yes opens where it is now
    }
    this.#opening = true;
    try { await this.#hooks.open({ serverUrl: s.address, id: f.projectId, name: f.name }); } catch (err) {
      if (seq === this.#seq) this.#hooks.notify(`Couldn't open the host's project — ${err.message}`, 'fail');
    } finally { this.#opening = false; }
    if (seq !== this.#seq) { this.#hooks.late?.(s.address); return; }   // reset under it: the pairing is gone
    const next = this.#queued;
    this.#queued = null;
    // The same project again is already here: its load may not have linked the editor yet.
    if (next && next.projectId !== f.projectId) return this.follow(next);
  }

  // The guest's join settled: the lead that came during it is followed now.
  joined() {
    const f = this.#pending;
    this.#pending = null;
    if (f) this.follow(f);
  }

  reset() {
    clearTimeout(this.#leadTimer);
    this.#leadTimer = null;
    this.#pending = null;
    this.#queued = null;
    this.#asked = false;
    this.#asking = false;
    this.#seq += 1;
  }
}
