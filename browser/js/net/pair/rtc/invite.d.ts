// A WebRTC pairing's hand-over in codes, with each side's verification code.
import type { TurnServer } from './link.js';
import type { RtcLink } from './link.js';

/** `turn` defaults to this session's held relay login; the code never carries it. */
export interface InviteOptions { name?: string; stun?: string; turn?: TurnServer | null; RTCPeerConnectionImpl?: typeof RTCPeerConnection; }
export declare const createInvite: (opts?: InviteOptions) => Promise<{
  code: string; secret: string;
  /** True once an answer has decoded: the invite is used up, connected or not. */
  readonly spent: boolean;
  accept(answerCode: string): Promise<{ link: RtcLink; peerName: string; verification: string }>;
  cancel(): void;
}>;
export declare const answerInvite: (offerCode: string, opts?: InviteOptions) => Promise<{
  code: string; secret: string; hostName: string; verification: string; link: Promise<RtcLink>; cancel(): void;
}>;
