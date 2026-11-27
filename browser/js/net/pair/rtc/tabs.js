// The same-browser relay for pairing codes: other tabs of this origin answer a roll call, take an
// invite addressed to them, and send their answer back — the codes of §8 on a BroadcastChannel.
// A message is data: a code still goes through decodeCode and its caps.
import PAIR from '../../../../../common/config/pair.json' with { type: 'json' };
import { Emitter } from '../../../core/emitter.js';
import { randomChars } from '../../../core/randomId.js';
import { charCount, cutChars } from '../deviceName.js';

const CHANNEL = 'stencil_pair';
const ROLL_CALL_MS = 300;
const MAX_CODE = PAIR.code.maxCodeChars;
// A relayed word, at most `max` code points (§4), or null; one past twice that in UTF-16 units is never counted.
const str = (v, max) => (typeof v === 'string' && v.length <= 2 * max && charCount(v) <= max ? v : null);

// A tab as its sibling tabs list it: they share this browser and machine, so its picture names it.
// Only the relay carries that name; a code or a hello names the device (contract §5).
export const tabLabel = (imageName) => (imageName ? `Tab · ${imageName}` : 'Tab with no image');

export class TabRelay {
  #channel = null; #bus = new Emitter();
  #pendingAnswers = new Map();   // to -> { resolve, reject }
  #offers = new Map();           // from -> AbortController of the offer still being asked about
  id = randomChars(10);

  constructor({ BroadcastChannelImpl = globalThis.BroadcastChannel, name = () => '' } = {}) {
    this.name = name;
    if (!BroadcastChannelImpl) return;
    try { this.#channel = new BroadcastChannelImpl(CHANNEL); } catch { this.#channel = null; return; }
    this.#channel.onmessage = (e) => this.#receive(e.data);
  }

  get available() { return !!this.#channel; }
  // An invite from another tab: { from, name, code, signal }, answered by reply(answerCode) or
  // decline(); `signal` aborts when that tab withdraws it.
  onOffer(cb) { return this.#bus.on('offer', cb); }

  #post(msg) { try { this.#channel?.postMessage({ ...msg, from: this.id }); } catch { /* closed */ } }

  #receive(d) {
    if (!d || typeof d !== 'object' || d.from === this.id || typeof d.from !== 'string') return;
    if (d.t === 'who') return this.#post({ t: 'here', to: d.from, name: cutChars(String(this.name() || ''), PAIR.caps.maxNameChars) });
    if (d.to !== this.id) return;
    if (d.t === 'here') return this.#bus.emit('here', { id: d.from, name: str(d.name, PAIR.caps.maxNameChars) ?? '' });
    if (d.t === 'withdraw') return this.#settleOffer(d.from, true);
    if (d.t === 'offer' && str(d.code, MAX_CODE)) {
      const from = d.from;
      this.#settleOffer(from, true);
      const asked = new AbortController();
      this.#offers.set(from, asked);
      // A tab that closed never withdraws: past caps.maxGuests the oldest prompt goes.
      for (const old of this.#offers.keys()) { if (this.#offers.size <= PAIR.caps.maxGuests) break; this.#settleOffer(old, true); }
      return this.#bus.emit('offer', {
        from, name: str(d.name, PAIR.caps.maxNameChars) ?? '', code: d.code, signal: asked.signal,
        reply: (code) => { this.#settleOffer(from); this.#post({ t: 'answer', to: from, code }); },
        decline: (busy = false) => { this.#settleOffer(from); this.#post({ t: 'decline', to: from, busy }); },
      });
    }
    const waiting = this.#pendingAnswers.get(d.from);
    if (!waiting || (d.t !== 'answer' && d.t !== 'decline')) return;
    this.#pendingAnswers.delete(d.from);
    if (d.t === 'decline') waiting.reject(Object.assign(new Error(d.busy ? 'that tab is already pairing' : 'the other tab declined'), { code: d.busy ? 'busy' : 'refused' }));
    else if (str(d.code, MAX_CODE)) waiting.resolve(d.code);
    else waiting.reject(Object.assign(new Error('the other tab sent no usable answer'), { code: 'badCode' }));
  }

  #settleOffer(from, withdrawn = false) {
    const asked = this.#offers.get(from);
    this.#offers.delete(from);
    if (withdrawn) asked?.abort();
  }

  // The other tabs of this browser that answer within the roll call.
  async discover(ms = ROLL_CALL_MS) {
    if (!this.#channel) return [];
    const seen = new Map();
    const off = this.#bus.on('here', (t) => seen.set(t.id, t));
    this.#post({ t: 'who' });
    await new Promise((r) => setTimeout(r, ms));
    off();
    return [...seen.values()];
  }

  // Sends an invite to one tab; resolves with its answer code, rejects when it declines.
  invite(to, { code, name = '' }, timeoutMs = PAIR.timing.helloTimeoutMs) {
    this.#pendingAnswers.get(to)?.reject(Object.assign(new Error('a newer invite went to that tab'), { code: 'replaced' }));
    return new Promise((resolve, reject) => {
      const waiting = {
        resolve: (c) => { clearTimeout(timer); resolve(c); },
        reject: (e) => { clearTimeout(timer); if (this.#pendingAnswers.get(to) === waiting) this.#pendingAnswers.delete(to); reject(e); },
      };
      const timer = setTimeout(() => waiting.reject(new Error('the other tab did not answer')), timeoutMs);
      this.#pendingAnswers.set(to, waiting);
      this.#post({ t: 'offer', to, name, code });
    });
  }

  // Takes back an invite still waiting for its answer: the other tab's prompt closes.
  withdraw(to) {
    const waiting = this.#pendingAnswers.get(to);
    if (!waiting) return;
    this.#pendingAnswers.delete(to);
    this.#post({ t: 'withdraw', to });
    waiting.reject(Object.assign(new Error('the invite was withdrawn'), { code: 'cancelled' }));
  }

  close() {
    for (const w of this.#pendingAnswers.values()) w.reject(new Error('the relay closed'));
    for (const asked of this.#offers.values()) asked.abort();
    this.#offers.clear();
    this.#pendingAnswers.clear();
    try { this.#channel?.close(); } catch { /* closed */ }
    this.#channel = null;
    this.#bus.clear();
  }
}
