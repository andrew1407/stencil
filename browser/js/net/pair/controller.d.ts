// The app's pairing: hosting, invites, joining and leaving, driven by the Pair window and stencil.pair.
import type { TabRelay, TabOffer } from './rtc/tabs.js';
import type { PairFollow } from './follow.js';
import type { PairLinks } from './links.js';
import type { PairChatEntry } from './chat.js';
import type { ChatEntryIn } from './host/guests.js';

export interface PairState {
  role: '' | 'host' | 'guest'; status: string; address: string; peerName: string;
  /** Each guest with its own verification code (a host's; contract §8). */
  peers: { id: string; name: string; kind: string; verification: string; tabId: string; access: 'edit' | 'view' }[]; shared: string[]; verification: string; endCode: string;
  /** Guests follow this host's editor (contract §6a); on unless turned off. */
  follow: boolean;
  /** As guest, what the host lets it do (contract §6b); 'edit' otherwise. */
  access: 'edit' | 'view';
  /** This side's own Disconnect ended the pairing: nothing to say about it. */
  left: boolean;
  /** As host, its assistant chat is shared with every guest (contract §6c); off for every new pairing. */
  chatShare: boolean;
}
/** As host, one guest came, changed access or went (`code` is the close's, on `left`). */
/** `fileRemoved`: the guest deleted one of a shared project's files (`kind`), which no event tells the host (§6). */
export interface PairPeerEvent { type: 'joined' | 'access' | 'left' | 'fileRemoved'; guest: { id: string; name: string; own: boolean; kind: string; access: 'edit' | 'view' }; code?: string; projectId?: string; kind?: string; project?: string }
export interface PendingInvite {
  code: string;
  /** An answer decoded: a failed connection cannot be retried on this invite. */
  readonly spent: boolean;
  /** Withdrawn after `inviteTtl` ms unanswered; its place under the cap is free again. */
  readonly expired: boolean;
  /** What its guest gets once welcomed (contract §6b); 'edit' unless chosen. */
  access: 'edit' | 'view';
  /** `tabId` names the tab of this browser the answer came from, so its row can stand aside. */
  accept(answerCode: string, opts?: { tabId?: string }): Promise<{ peerName: string; verification: string }>;
  cancel(): void;
}
export declare class PairController {
  constructor(app: unknown, opts?: { RTCPeerConnectionImpl?: typeof RTCPeerConnection; BroadcastChannelImpl?: typeof BroadcastChannel; name?: () => string });
  readonly relay: TabRelay;
  /** Following the host's editor: `follow.on` is the host's setting. */
  readonly follow: PairFollow;
  /** As guest: the local projects standing for the host's, in memory only. */
  readonly links: PairLinks;
  /** '' = none. */
  stun: string;
  verification: string;
  /** ms an unanswered invite stays open (timing.inviteTtlMs). */
  inviteTtl: number;
  readonly state: PairState;
  readonly active: boolean;
  onChange(cb: (s: PairState) => void): () => void;
  onTabOffer(cb: (offer: TabOffer) => void): () => void;
  onPeer(cb: (e: PairPeerEvent) => void): () => void;
  /** §6c, as guest: the host's shared chat — `{ on }` or `{ entry }`. */
  onChat(cb: (c: { on: boolean } | { entry: PairChatEntry }) => void): () => void;
  /** §6c, as host: a guest's message to the shared chat. */
  onChatPost(cb: (p: { guest: { id: string; name: string; access: 'edit' | 'view' }; text: string; images: Array<{ type: string; bytes: Uint8Array }>; done: () => void }) => void): () => void;
  /** As host, shares (or stops sharing) its assistant chat; off for every new pairing. */
  readonly chatShare: boolean;
  setChatShare(on: boolean): void;
  shareChat(entries: ChatEntryIn[] | null): void;
  chatEntry(e: ChatEntryIn): void;
  /** As host, holds a picture for an entry about to be sent and names its id ('' while not sharing). */
  chatImage(type: string, bytes: Uint8Array): string;
  /** Whether the host's assistant answered its last check, sent to guests while it shares (§6c). */
  chatStatus(ready: boolean): void;
  /** As guest, a message to the host's shared chat. */
  postChat(text: string, images?: Array<{ type: string; data: string }>): Promise<unknown>;
  /** As guest, one of the host's shared-chat pictures; rejects with `status` 404 once the host no longer holds it. */
  chatPicture(id: string): Promise<Blob>;
  /** The name this device pairs as. */
  displayName(): string;
  host(opts?: { ids?: string[] }): Promise<PairState>;
  share(id: string): Promise<void>;
  unshare(id: string): void;
  projectOpened(id: string | null): void;
  /** How many more invites fit under caps.maxGuests: open invites, offers still gathering and guests' links (welcomed or awaiting their hello) all count. */
  readonly inviteRoom: number;
  invite(): Promise<PendingInvite>;
  /** Rejects with code 'cancelled' once cancelTabInvite(tabId) takes it back. */
  inviteTab(tabId: string, access?: 'edit' | 'view'): Promise<{ peerName: string; verification: string }>;
  cancelTabInvite(tabId: string): void;
  /** A waiting tab invite's guest access (§6b); nothing once the tab is welcomed or the invite is gone. */
  setTabInviteAccess(tabId: string, access: 'edit' | 'view'): void;
  /** `joined` rejects with an error whose `code` is a string, `linkLost` when the cause named none. */
  join(offerCode: string): Promise<{ code: string; hostName: string; verification: string; joined: Promise<string> }>;
  acceptTabOffer(offer: TabOffer): Promise<string>;
  leave(): void;
  /** As host: disconnects one guest (`bye removed`); the others stay. */
  removeGuest(id: string): boolean;
  /** Sets a joined guest's access (contract §6b) and tells it; false for no such guest. */
  setGuestAccess(id: string, access: 'edit' | 'view'): boolean;
  /** As a viewer guest, true while `link` is the host's: that editor offers no edit (contract §6b). */
  viewing(link: { address?: string } | null | undefined): boolean;
  /** As guest: the editor leaves the host's project for a fresh local one. */
  leaveHostProject(): void;
  dispose(): void;
}
