import type { PairChatEntry } from './chat.js';
// One pairing as the app holds it, host or guest, adopted into the ConnectionManager.
import type { ConnectionManager } from '../connectionManager.js';
import type { PairLink } from './link.js';
import type { PairHostStore, ShareEntry, HostBacking, ProjectRecord } from './host/store.js';
import type { HostGuest, PairFocus, ChatEntryIn } from './host/guests.js';

export type PairStatus = 'idle' | 'hosting' | 'joining' | 'joined' | 'ended';
/** The close code an error ends a pairing with: its own when it names one of pair.json's, else `linkLost`. */
export declare const endCodeOf: (err: unknown) => string;
export declare class PairSession {
  constructor(opts: { connections: ConnectionManager; name?: string; clientId?: string });
  role: '' | 'host' | 'guest';
  status: PairStatus;
  peerName: string;
  address: string;
  endCode: string;
  /** The joined link's kind ('rtc' | 'loopback'); '' until joined. */
  via?: string;
  readonly name: string;
  readonly clientId: string;
  readonly store: PairHostStore | null;
  readonly peers: { id: string; name: string; kind: string; verification: string; tabId: string; access: 'edit' | 'view' }[];
  /** As guest, what the host lets it do (contract §6b). */
  access: 'edit' | 'view';
  readonly active: boolean;
  /** As host, links of guests welcomed or still awaiting their hello (§8). */
  readonly guestLinks: number;
  onStatus(cb: (s: PairSession) => void): () => void;
  /** As a guest: where the host's editor leads (contract §6a). */
  onFocus(cb: (focus: PairFocus) => void): () => void;
  /** §6c: as guest, the host's shared chat — `{ on }` or `{ entry }`. */
  onChat(cb: (c: { on: boolean } | { entry: PairChatEntry }) => void): () => void;
  /** §6c: as host, a guest's message to the shared chat. */
  onChatPost(cb: (p: { guest: { id: string; name: string; access: 'edit' | 'view' }; text: string; images: Array<{ type: string; bytes: Uint8Array }>; done: () => void }) => void): () => void;
  /** As host: a guest (never the own) joined, changed access or left; quiet while the whole pairing ends. */
  onPeer(cb: (e: { type: 'joined' | 'access' | 'left' | 'fileRemoved'; guest: { id: string; name: string; own: boolean; kind: string; access: 'edit' | 'view' }; code?: string; projectId?: string; kind?: string; project?: string }) => void): () => void;
  /** A host that cannot start leaves, giving back every link, timer and connection it took. */
  host(opts?: { entries?: ShareEntry[]; backing?: HostBacking }): Promise<string>;
  addGuestLink(link: PairLink, opts?: { secret?: string; access?: 'edit' | 'view' | (() => 'edit' | 'view') }): HostGuest | null;
  share(entry: ShareEntry): ProjectRecord | undefined;
  unshare(id: string): boolean;
  /** As host: ends one guest's link (`bye removed`); the pairing goes on. */
  /** A join whose link never arrived: ended with `code` (default linkLost); a live session leaves. */
  fail(code?: string): void;
  removeGuest(id: string): boolean;
  /** Sets a joined guest's access and tells it; false for no such guest. */
  setGuestAccess(id: string, access: 'edit' | 'view'): boolean;
  /** As host: leads every guest's editor (null stops leading). */
  focus(f: PairFocus | null): void;
  /** §6c: `entries` (oldest first) becomes the shared transcript; null stops sharing. */
  shareChat(entries: ChatEntryIn[] | null): void;
  chatEntry(e: ChatEntryIn): void;
  /** As host, holds a picture for an entry about to be sent and names its id ('' while not sharing). */
  chatImage(type: string, bytes: Uint8Array): string;
  /** Whether the host's assistant answered its last check, sent to guests while it shares (§6c). */
  chatStatus(ready: boolean): void;
  readonly chatShared: boolean;
  /** As guest, a message to the host's shared chat. */
  postChat(text: string, images?: Array<{ type: string; data: string }>): Promise<unknown>;
  /** As guest, one of the host's shared-chat pictures; rejects with `status` 404 once the host no longer holds it,
   * and as unreadable when its header breaks §6c's rules. */
  chatPicture(id: string): Promise<Blob>;
  /** Rejects when the pairing ends before the join is live, a leave during the handshake included. */
  join(link: PairLink, opts?: { secret?: string }): Promise<string>;
  leave(code?: string): void;
}
