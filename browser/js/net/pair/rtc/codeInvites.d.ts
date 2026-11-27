// A host's open code invites (contracts/pair §8): their places under caps.maxGuests, their expiry.
import type { PendingInvite } from '../controller.js';

export interface MadeInvite { code: string; secret: string; readonly spent: boolean; accept(answerCode: string): Promise<{ link: unknown; peerName: string; verification: string }>; cancel(): void; }
export interface CodeInvitesHooks {
  hosting(): boolean;
  /** Links of guests but the host's own, welcomed or awaiting their hello. */
  guestLinks(): number;
  make(): Promise<MadeInvite>;
  admit(inv: MadeInvite, link: unknown, verification: string, access: () => 'edit' | 'view'): void;
  changed(): void;
}
export declare class CodeInvites {
  constructor(hooks: CodeInvitesHooks);
  /** ms an unanswered invite stays open (timing.inviteTtlMs). */
  ttl: number;
  /** How many more invites fit: open ones, ones still gathering and guests' links all hold a place. */
  readonly room: number;
  /** Holds its place before it gathers and gives it back if the offer cannot be made. */
  open(): Promise<PendingInvite>;
  clear(): void;
}
