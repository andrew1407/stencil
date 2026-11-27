// The pictures of a host's shared chat (contracts/pair/pair-contract.md §6c), each under a random id
// its guests read by GET /pair/chat/images/{id}: at most caps.maxChatImageStore bytes, the oldest going first.
// Desktop twin: desktop/src/net/pair/host/PairHostChat.cpp.
import PAIR from '../../../../../common/config/pair.json' with { type: 'json' };
import { isChatImageType } from '../chat.js';
import { randomChars } from '../../../core/randomId.js';

const newImageId = () => randomChars(16);

export class ChatImageStore {
  #held = new Map();   // id → { type, bytes }, oldest first
  #bytes = 0;
  #caps;

  constructor({ caps } = {}) { this.#caps = { ...PAIR.caps, ...caps }; }

  get size() { return this.#held.size; }
  get bytes() { return this.#bytes; }

  // A new id for the picture, held while it fits; one past caps.maxChatImageBytes, or of another type, is never held.
  add(type, bytes) {
    let id = newImageId();
    while (this.#held.has(id)) id = newImageId();
    if (!isChatImageType(type) || !(bytes instanceof Uint8Array) || bytes.length > this.#caps.maxChatImageBytes) return id;
    this.#held.set(id, { type, bytes });
    this.#bytes += bytes.length;
    for (const old of this.#held.keys()) {
      if (this.#bytes <= this.#caps.maxChatImageStore) break;
      this.drop(old);
    }
    return id;
  }

  get(id) { return this.#held.get(id) ?? null; }

  drop(id) {
    const pic = this.#held.get(id);
    if (!pic) return;
    this.#held.delete(id);
    this.#bytes -= pic.bytes.length;
  }

  // Only the pictures `entries` name stay: an entry gone takes its pictures with it.
  keepFor(entries) {
    const named = new Set();
    for (const e of entries) for (const p of e.images || []) named.add(p.id);
    for (const id of [...this.#held.keys()]) if (!named.has(id)) this.drop(id);
  }

  clear() { this.#held.clear(); this.#bytes = 0; }
}
