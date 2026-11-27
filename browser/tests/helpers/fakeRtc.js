// An in-process RTCPeerConnection for the pairing suites: an offer and its answer find each other
// by an id in the SDP, then one data channel pair opens; counts every connection still open. As the
// spec has it, a connection's own close() fires no event on its side: only the peer hears its channel close.
import { randomBytes } from 'node:crypto';

const offers = new Map();   // id -> pc
export const live = new Set();

class FakeChannel extends EventTarget {
  peer = null; readyState = 'connecting'; bufferedAmount = 0; bufferedAmountLowThreshold = 0; binaryType = 'blob';
  constructor(label) { super(); this.label = label; }
  send(data) {
    if (this.readyState !== 'open') throw new Error('channel not open');
    const copy = data.slice().buffer;
    queueMicrotask(() => this.peer?.readyState === 'open' && this.peer.dispatchEvent(Object.assign(new Event('message'), { data: copy })));
  }
  open() { this.readyState = 'open'; this.dispatchEvent(new Event('open')); }
  close() {
    if (this.readyState === 'closed') return;
    this.readyState = 'closed';
    queueMicrotask(() => this.dispatchEvent(new Event('close')));
    this.peer?.close();
  }
  // Its connection closed: no event here, the peer's channel closes.
  drop() {
    if (this.readyState === 'closed') return;
    this.readyState = 'closed';
    this.peer?.close();
  }
}

const sdpOf = (id, fp, type) => `v=0\r\no=- 1 2 IN IP4 127.0.0.1\r\ns=-\r\na=x-fake:${id}\r\na=x-type:${type}\r\na=fingerprint:sha-256 ${fp}\r\n`;

export class FakeRTCPeerConnection extends EventTarget {
  id = randomBytes(6).toString('hex');
  fp = [...randomBytes(32)].map((b) => b.toString(16).padStart(2, '0').toUpperCase()).join(':');
  localDescription = null; iceGatheringState = 'new'; connectionState = 'new';
  channel = null; remote = null;
  constructor(config) { super(); this.config = config; live.add(this); }
  createDataChannel(label) { this.channel = new FakeChannel(label); return this.channel; }
  async createOffer() { return { type: 'offer', sdp: sdpOf(this.id, this.fp, 'offer') }; }
  async createAnswer() { return { type: 'answer', sdp: sdpOf(this.id, this.fp, 'answer') }; }
  async setLocalDescription(d) {
    this.localDescription = d;
    if (d.type === 'offer') offers.set(this.id, this);
    queueMicrotask(() => { this.iceGatheringState = 'complete'; this.dispatchEvent(new Event('icegatheringstatechange')); });
  }
  async setRemoteDescription(d) {
    const id = /a=x-fake:(\w+)/.exec(d.sdp)?.[1];
    if (d.type === 'offer') { this.remote = offers.get(id) ?? null; return; }
    const answerer = [...live].find((pc) => pc.id === id);
    if (!answerer || !this.channel) throw new Error('unknown answer');
    offers.delete(this.id);
    const theirs = new FakeChannel(this.channel.label);
    theirs.peer = this.channel; this.channel.peer = theirs;
    answerer.channel = theirs;
    queueMicrotask(() => {
      this.connectionState = answerer.connectionState = 'connected';
      answerer.dispatchEvent(Object.assign(new Event('datachannel'), { channel: theirs }));
      theirs.open(); this.channel.open();
    });
  }
  close() {
    if (this.connectionState === 'closed') return;
    this.connectionState = 'closed';
    offers.delete(this.id);
    live.delete(this);
    this.channel?.drop();
  }
}
