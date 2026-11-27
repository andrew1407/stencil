// A host's invites to the other tabs of this browser, withdrawable at any point (contract §8).
import type { TabRelay } from './tabs.js';
import type { PendingInvite } from '../controller.js';

export declare class TabInvites {
  constructor(deps: { invite: () => Promise<PendingInvite>; relay: TabRelay });
  /** Resolves once the tab's guest is let in; rejects with code 'cancelled' once `cancel(tabId)` withdraws it. */
  open(tabId: string, access: 'edit' | 'view'): Promise<{ peerName: string; verification: string }>;
  cancel(tabId: string): void;
  setAccess(tabId: string, access: 'edit' | 'view'): void;
}
