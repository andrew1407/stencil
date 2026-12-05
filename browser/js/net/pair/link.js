// The link every pairing body implements — send, onMessage, onClose, close, maxChunk,
// bufferedAmount (contracts/pair/pair-contract.md §2) — and the in-memory loopback pair.
// Desktop twin: desktop/src/net/pair/PairLink.hpp.
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };

export class PairLink {
  #onMessage = new Set();
  #onClose = new Set();
  #closed = false;
  closeCode = '';
  verification = '';   // a host's guest link: that guest's own verification code (contract §8)

  constructor({ maxChunk, kind }) { this.maxChunk = maxChunk; this.kind = kind; }

  get closed() { return this.#closed; }
  get bufferedAmount() { return 0; }
  get listenerCount() { return this.#onMessage.size + this.#onClose.size; }

  onMessage(cb) { this.#onMessage.add(cb); return () => this.#onMessage.delete(cb); }
  onClose(cb) { this.#onClose.add(cb); return () => this.#onClose.delete(cb); }

  // Bodies call these two: one inbound message, and the one end of the link.
  deliver(bytes) {
    if (this.#closed) return;
    for (const cb of this.#onMessage) cb(bytes);
  }

  ended(code = 'linkLost') {
    if (this.#closed) return;
    this.#closed = true;
    this.closeCode = code;
    const subs = [...this.#onClose];
    this.#onMessage.clear();
    this.#onClose.clear();
    for (const cb of subs) { try { cb(code); } catch { /* listener error */ } }
  }

  // Resolves when the queued bytes may have drained; a body with a low-water event overrides it.
  drained() { return new Promise((resolve) => setTimeout(resolve, 10)); }

  send() { throw new Error('send() is the body\'s'); }
  close(code = 'leaving') { this.ended(code); }
}

class LoopbackLink extends PairLink {
  peer = null;
  #queued = 0;
  constructor(maxChunk) { super({ maxChunk, kind: 'loopback' }); }

  get bufferedAmount() { return this.#queued; }
  // Every queued delivery runs before this microtask, so the queue is empty when it resolves.
  drained() { return new Promise((resolve) => queueMicrotask(resolve)); }

  send(bytes) {
    if (this.closed) throw new Error('link closed');
    if (bytes.byteLength > this.maxChunk) throw new Error('frame over the link chunk');
    const copy = bytes.slice();
    this.#queued += copy.byteLength;
    queueMicrotask(() => {
      this.#queued -= copy.byteLength;
      this.peer?.deliver(copy);
    });
  }

  close(code = 'leaving') {
    const peer = this.peer;
    this.ended(code);
    queueMicrotask(() => peer?.ended(code));
  }
}

// Two ends of one in-memory link, delivering in order on the microtask queue.
export const loopbackPair = ({ maxChunk = PAIR.chunk.loopback } = {}) => {
  const a = new LoopbackLink(maxChunk);
  const b = new LoopbackLink(maxChunk);
  a.peer = b; b.peer = a;
  return [a, b];
};
