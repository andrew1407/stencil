// A host's shared assistant chat (contracts/pair/pair-contract.md §6c): the transcript every guest is sent,
// its pictures, its assistant's reachability, and the guests' messages still waiting for their answer.
// Desktop twin: desktop/src/net/pair/host/PairHostChat.cpp.
import PAIR from '../../../../../common/config/pair.json' with { type: 'json' };
import { ChatImageStore } from './chatImages.js';
import { chatEntryOf } from '../chat.js';

// hooks: guests() — the welcomed guests but the host's own, send(guest, msg), view(guest), onChat(post).
export class SharedChat {
  #hooks;
  #entries = null;   // the shared transcript by entry id, or null while the host does not share
  #ready = false;
  #waiting = new Map();   // this sharing's messages handed to `onChat` and not yet `done()` -> their guest's id
  #pictures = new ChatImageStore();   // the shared transcript's, held only while it shares

  constructor(hooks) { this.#hooks = hooks; }

  get shared() { return !!this.#entries; }

  // `entries` (oldest first) becomes the shared transcript, every guest's restarting from it; null stops sharing.
  share(entries) {
    const was = this.shared;
    this.#entries = entries ? new Map() : null;
    if (!entries) this.#waiting = new Map();
    for (const e of entries || []) this.#keep(chatEntryOf(e));
    this.#pictures.keepFor(this.#entries?.values() || []);
    if (this.shared || was) for (const g of this.#hooks.guests()) this.joined(g);
  }

  // One entry added or changed while the host shares; dropped while it does not.
  entry(e) {
    if (!this.#entries) return;
    const msg = chatEntryOf(e);
    this.#keep(msg);
    for (const g of this.#hooks.guests()) this.#hooks.send(g, msg);
  }

  // A picture held for an entry about to be sent, its id for the entry's `images` — the transcript a share starts
  // with names its pictures first; share() keeps only those its entries name. One read back.
  image(type, bytes) { return this.#pictures.add(type, bytes); }
  picture(id) { return this.#entries ? this.#pictures.get(id) : null; }

  // Whether the host's assistant answered its last check (`chatStatus`), sent while it shares.
  status(ready) {
    this.#ready = !!ready;
    if (this.#entries) for (const g of this.#hooks.guests()) this.#hooks.send(g, { type: 'chatStatus', ready: this.#ready });
  }

  // A guest just welcomed, or every guest as sharing starts or stops: `chat`, the transcript, the status.
  joined(g) {
    this.#hooks.send(g, { type: 'chat', on: this.shared });
    if (!this.#entries) return;
    for (const msg of this.#entries.values()) this.#hooks.send(g, msg);
    this.#hooks.send(g, { type: 'chatStatus', ready: this.#ready });
  }

  // The responder's view of it; a message waits until the app calls its `done()`, as it answers or drops it.
  get hook() {
    const waiting = this.#waiting;
    return {
      shared: () => this.shared,
      waiting: () => waiting.size,
      waitingOf: (g) => [...waiting.values()].filter((id) => id === g.id).length,
      image: (id) => this.picture(id),
      post: (g, text, images = []) => {
        const ticket = {};
        waiting.set(ticket, g.id);
        this.#hooks.onChat({ guest: this.#hooks.view(g), text, images, done: () => waiting.delete(ticket) });
      },
    };
  }

  // A replaced entry keeps its place (§6c): a Map's set on a held key leaves its order alone.
  #keep(msg) {
    if (msg.id < 1) return;
    const was = this.#entries.get(msg.id);
    this.#entries.set(msg.id, msg);
    let gone = was ? was.images.filter((p) => !msg.images.some((q) => q.id === p.id)) : [];
    while (this.#entries.size > PAIR.caps.maxChatEntries) {
      const old = this.#entries.keys().next().value;
      gone = gone.concat(this.#entries.get(old).images);
      this.#entries.delete(old);
    }
    for (const p of gone) this.#pictures.drop(p.id);
  }

  close() {
    this.#entries = null;
    this.#waiting = new Map();
    this.#pictures.clear();
  }
}
