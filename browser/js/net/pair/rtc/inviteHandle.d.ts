// One invite code's handle: its guest's access, its accept and its cancel.
import type { PairLink } from '../link.js';

export interface InviteHandle {
  readonly code: string;
  readonly spent: boolean;
  readonly expired: boolean;
  /** What the guest gets once welcomed (contract §6b); 'edit' unless chosen. */
  access: 'edit' | 'view';
  accept(answerCode: string, opts?: { tabId?: string }): Promise<{ peerName: string; verification: string }>;
  cancel(): void;
}
export declare const inviteHandle: (inv: { code: string; spent: boolean; secret: string; accept(code: string): Promise<{ link: PairLink; peerName: string; verification: string }>; cancel(): void },
  hooks: { expired: () => boolean; withdraw: () => void; admit: (link: PairLink, verification: string, access: () => 'edit' | 'view') => void; changed: () => void }) => InviteHandle;
