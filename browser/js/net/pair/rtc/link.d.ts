// The WebRTC body of a pairing link, and the two halves of its no-trickle hand-over.
import { PairLink } from '../link.js';

export declare class RtcLink extends PairLink {
  constructor(pc: RTCPeerConnection, channel: RTCDataChannel);
}
/** A TURN relay and its login, kept out of the URL. */
export interface TurnServer { url: string; username: string; credential: string; }
export interface RtcOptions { RTCPeerConnectionImpl?: typeof RTCPeerConnection; stun?: string; turn?: TurnServer | null; openTimeoutMs?: number; }
export declare const startOffer: (opts?: RtcOptions) => Promise<{ sdp: string; accept(answerSdp: string): Promise<RtcLink>; cancel(): void }>;
export declare const answerOffer: (offerSdp: string, opts?: RtcOptions) => Promise<{ sdp: string; link: Promise<RtcLink>; cancel(): void }>;
