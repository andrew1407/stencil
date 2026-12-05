// The host's end of a pairing: hellos judged, requests answered, events fanned out.
import type { PairLink } from '../link.js';
import type { PairHostStore } from './store.js';
import type { Caps } from '../frames.js';
import type { Timing } from '../endpoint.js';

/** What the host's editor shows (contract §6a). */
export interface PairFocus { projectId: string | null; name: string; }
/** What a guest may do (contract §6b). */
export type PairAccess = 'edit' | 'view';
export interface GuestView { id: string; name: string; own: boolean; kind: string; access: PairAccess; }
export interface HostGuest { id: string; link: PairLink; welcomed: boolean; own: boolean; name: string; tokens: Set<string>; access: PairAccess | (() => PairAccess); }
export type { ChatImageRef, ChatEntryWire, ChatEntryIn } from '../chat.js';
export declare const newLinkId: () => string;
/** The host's shared chat (§6c). */
export interface SharedChatHandle {
  /** `entries` (oldest first) becomes the shared transcript, every guest's restarting from it; null stops sharing. */
  share(entries: ChatEntryIn[] | null): void;
  /** One entry added or changed while the host shares; dropped while it does not. */
  entry(e: ChatEntryIn): void;
  /** Holds a picture for an entry about to be sent and names its id; '' while the host does not share. */
  image(type: string, bytes: Uint8Array): string;
  /** A held picture of the shared transcript; null for any other, or while the host does not share. */
  picture(id: string): { type: string; bytes: Uint8Array } | null;
  /** Whether the host's assistant answered its last check, sent to guests while it shares. */
  status(ready: boolean): void;
  readonly shared: boolean;
}

export declare class PairHost {
  constructor(store: PairHostStore, opts?: { name?: string; onChange?: (c: { type: 'joined' | 'left' | 'access' | 'fileRemoved'; guest: GuestView; code?: string; projectId?: string; kind?: string; project?: string }) => void; onChat?: (p: { guest: GuestView; text: string; images: Array<{ type: string; bytes: Uint8Array }>; done: () => void }) => void });
  readonly linkId: string;
  readonly name: string;
  readonly store: PairHostStore;
  readonly guests: HostGuest[];
  readonly linkCount: number;
  /** Links of guests but the host's own, welcomed or still awaiting their hello (§8). */
  readonly guestLinks: number;
  /** Bytes every guest's unfinished requests hold together (§4). */
  readonly heldBytes: number;
  /** `secret` is the invite's: without one only the host's `own` guest is welcomed. Null when over maxGuests. */
  addLink(link: PairLink, opts?: { secret?: string; own?: boolean; access?: PairAccess | (() => PairAccess); timing?: Partial<Timing>; caps?: Partial<Caps> }): HostGuest | null;
  /** Leads every guest (not the host's own) to `projectId` (null: an empty editor); null stops leading. */
  focus(f: PairFocus | null): void;
  /** §6c: the shared chat, one handle for every layer above. */
  readonly chat: SharedChatHandle;
  /** Sets one guest's access and tells that guest; false for the host's own, no such guest or an unknown word. */
  setAccess(id: string, access: PairAccess): boolean;
  /** Closes one guest's link with `removed`; false for no such guest (the host's own never). */
  remove(id: string): boolean;
  close(code?: string): void;
}
