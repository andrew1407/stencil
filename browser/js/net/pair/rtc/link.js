// The WebRTC body of a pairing link: one ordered, reliable data channel, the complete SDP after
// ICE gathering (no trickle), and the buffer's low-water mark for backpressure (contracts/pair §2, §8).
// The constructor is injected, as fetchImpl is. Desktop twin: desktop/src/net/pair/rtc/RtcLink.cpp.
import PAIR from '../../../../../common/config/pair.json' with { type: 'json' };
import { PairLink } from '../link.js';

const RTC = PAIR.rtc;
// ms a closing channel has to hand over what it buffered (the parting bye) before its connection is cut.
const BYE_FLUSH_MS = 2000;

export class RtcLink extends PairLink {
  #pc; #channel; #unbind;

  constructor(pc, channel) {
    super({ maxChunk: PAIR.chunk.rtc, kind: 'rtc' });
    this.#pc = pc;
    this.#channel = channel;
    channel.binaryType = 'arraybuffer';
    channel.bufferedAmountLowThreshold = RTC.bufferedLowBytes;
    const onMessage = (ev) => {
      if (typeof ev.data === 'string') { this.close('badFrame'); return; }
      this.deliver(new Uint8Array(ev.data));
    };
    const onClose = () => this.#end('linkLost');
    const onState = () => { if (['failed', 'closed'].includes(pc.connectionState)) this.#end('linkLost'); };
    channel.addEventListener('message', onMessage);
    channel.addEventListener('close', onClose);
    pc.addEventListener('connectionstatechange', onState);
    this.#unbind = () => {
      channel.removeEventListener('message', onMessage);
      channel.removeEventListener('close', onClose);
      pc.removeEventListener('connectionstatechange', onState);
    };
  }

  get bufferedAmount() { return this.#channel.bufferedAmount; }

  drained() {
    if (this.#channel.bufferedAmount <= RTC.bufferedLowBytes || this.closed) return Promise.resolve();
    return new Promise((resolve) => {
      const done = () => { this.#channel.removeEventListener('bufferedamountlow', done); off(); resolve(); };
      this.#channel.addEventListener('bufferedamountlow', done);
      const off = this.onClose(done);
    });
  }

  send(bytes) {
    if (this.closed || this.#channel.readyState !== 'open') throw new Error('link closed');
    this.#channel.send(bytes);
  }

  close(code = 'leaving') { this.#end(code); }

  // The channel closes once its buffer has left; the connection only after it, or the bye is cut off
  // and the peer reads a plain drop.
  #end(code) {
    if (this.closed) return;
    this.#unbind();
    const pc = this.#pc;
    const channel = this.#channel;
    const shut = () => { clearTimeout(timer); try { pc.close(); } catch { /* already closed */ } };
    const timer = setTimeout(shut, BYE_FLUSH_MS);
    timer.unref?.();
    if (channel.readyState === 'closed') shut(); else channel.addEventListener('close', shut, { once: true });
    try { channel.close(); } catch { shut(); }
    this.ended(code);
  }
}

// The local description once ICE gathering completes, or what gathered by gatherTimeoutMs.
const gathered = (pc, ms = PAIR.timing.gatherTimeoutMs) => new Promise((resolve) => {
  if (pc.iceGatheringState === 'complete') { resolve(pc.localDescription.sdp); return; }
  const done = () => {
    clearTimeout(timer);
    pc.removeEventListener('icegatheringstatechange', check);
    resolve(pc.localDescription.sdp);
  };
  const check = () => { if (pc.iceGatheringState === 'complete') done(); };
  const timer = setTimeout(done, ms);
  pc.addEventListener('icegatheringstatechange', check);
});

// ICE finding no path ends a wait at once, rather than at the open timeout.
const STATE_EVENTS = ['connectionstatechange', 'iceconnectionstatechange'];
const onFailed = (pc, cb) => {
  const check = () => { if (pc.connectionState === 'failed' || pc.iceConnectionState === 'failed') cb(new Error('the connection failed')); };
  for (const t of STATE_EVENTS) pc.addEventListener?.(t, check);
  return () => { for (const t of STATE_EVENTS) pc.removeEventListener?.(t, check); };
};

// A peer connection's own close() fires no event (as the spec has it), so a cancel settles the wait by `signal`.
const channelOpen = (pc, channel, ms, signal) => new Promise((resolve, reject) => {
  const timer = setTimeout(() => fail(new Error('the peer did not connect in time')), ms);
  const closed = () => fail(new Error('the peer closed the channel'));
  const cancelled = () => fail(new Error('the invite was cancelled'));
  const settle = () => {
    clearTimeout(timer);
    unwatch();
    channel.removeEventListener('open', ready);
    channel.removeEventListener('close', closed);
    signal?.removeEventListener('abort', cancelled);
  };
  const fail = (err) => { settle(); try { pc.close(); } catch { /* closed */ } reject(err); };
  const ready = () => { settle(); resolve(new RtcLink(pc, channel)); };
  const unwatch = onFailed(pc, fail);
  channel.addEventListener('close', closed, { once: true });
  signal?.addEventListener('abort', cancelled, { once: true });
  if (signal?.aborted) cancelled();
  else if (channel.readyState === 'open') ready();
  else channel.addEventListener('open', ready, { once: true });
  // A connection that failed before this watch began gives up now, not at the timeout.
  if (pc.connectionState === 'failed' || pc.iceConnectionState === 'failed') fail(new Error('the connection failed'));
});

// The relay's login rides in its own fields, never in its URL (contract §8).
const iceConfig = (stun, turn) => ({
  iceServers: [...(stun ? [{ urls: stun }] : []), ...(turn ? [{ urls: turn.url, username: turn.username, credential: turn.credential }] : [])],
});

// The host's half: an offer to hand over, then `accept(answerSdp)` resolves to the open link.
export const startOffer = async ({ RTCPeerConnectionImpl = globalThis.RTCPeerConnection, stun = '', turn = null, openTimeoutMs = PAIR.timing.helloTimeoutMs } = {}) => {
  if (!RTCPeerConnectionImpl) throw new Error('WebRTC is not available in this browser');
  const pc = new RTCPeerConnectionImpl(iceConfig(stun, turn));
  const stop = new AbortController();
  const cancel = () => { stop.abort(); try { pc.close(); } catch { /* closed */ } };
  try {
    const channel = pc.createDataChannel(RTC.channelLabel, { ordered: true });
    await pc.setLocalDescription(await pc.createOffer());
    const sdp = await gathered(pc);
    // The open clock starts with the answer: until then the offer lives as long as its invite (§8).
    const accept = async (answerSdp) => {
      if (stop.signal.aborted) throw new Error('the invite was cancelled');
      await pc.setRemoteDescription({ type: 'answer', sdp: answerSdp });
      return channelOpen(pc, channel, openTimeoutMs, stop.signal);
    };
    return { sdp, accept, cancel };
  } catch (err) { cancel(); throw err; }
};

// The guest's half: the answer to hand back, and the link once the host applied it.
export const answerOffer = async (offerSdp, { RTCPeerConnectionImpl = globalThis.RTCPeerConnection, stun = '', turn = null, openTimeoutMs = PAIR.timing.helloTimeoutMs } = {}) => {
  if (!RTCPeerConnectionImpl) throw new Error('WebRTC is not available in this browser');
  const pc = new RTCPeerConnectionImpl(iceConfig(stun, turn));
  const channelP = new Promise((resolve) => {
    const on = (ev) => { if (ev.channel.label === RTC.channelLabel) { pc.removeEventListener('datachannel', on); resolve(ev.channel); } };
    pc.addEventListener('datachannel', on);
  });
  let sdp;
  try {
    await pc.setRemoteDescription({ type: 'offer', sdp: offerSdp });
    await pc.setLocalDescription(await pc.createAnswer());
    sdp = await gathered(pc);
  } catch (err) { try { pc.close(); } catch { /* closed */ } throw err; }
  const stop = new AbortController();
  let timer, unwatch;
  const link = Promise.race([
    channelP.then((ch) => channelOpen(pc, ch, openTimeoutMs, stop.signal)),
    new Promise((_, reject) => {
      stop.signal.addEventListener('abort', () => reject(new Error('the answer was cancelled')), { once: true });
      timer = setTimeout(() => reject(new Error('the host did not connect in time')), openTimeoutMs);
      unwatch = onFailed(pc, reject);
    }),
  ]).finally(() => { clearTimeout(timer); unwatch(); stop.abort(); });
  link.catch(() => { try { pc.close(); } catch { /* closed */ } });
  // A cancel settles `link` now: else its open timer held the page for helloTimeoutMs.
  return { sdp, link, cancel: () => { stop.abort(); try { pc.close(); } catch { /* closed */ } } };
};
