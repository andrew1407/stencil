// A host's shared assistant chat (contracts/pair §6c): transcript, pictures, status, waiting messages.
import type { ChatEntryIn } from '../chat.js';
import type { GuestView, HostGuest } from './guests.js';

export interface SharedChatHooks {
  /** The welcomed guests but the host's own, their links open. */
  guests(): HostGuest[];
  send(guest: HostGuest, msg: object): void;
  view(guest: HostGuest): GuestView;
  onChat(post: { guest: GuestView; text: string; images: Array<{ type: string; bytes: Uint8Array }>; done: () => void }): void;
}
/** What the responder asks of the shared chat (§6c). */
export interface ChatHook {
  shared(): boolean;
  waiting(): number;
  waitingOf(guest: { id: string }): number;
  image(id: string): { type: string; bytes: Uint8Array } | null;
  post(guest: HostGuest, text: string, images?: Array<{ type: string; bytes: Uint8Array }>): void;
}
export declare class SharedChat {
  constructor(hooks: SharedChatHooks);
  readonly shared: boolean;
  /** `entries` (oldest first) becomes the transcript, every guest's restarting from it; null stops sharing. */
  share(entries: ChatEntryIn[] | null): void;
  entry(e: ChatEntryIn): void;
  /** Holds a picture for an entry about to be sent and names its id. */
  image(type: string, bytes: Uint8Array): string;
  picture(id: string): { type: string; bytes: Uint8Array } | null;
  status(ready: boolean): void;
  /** Sends one guest `chat`, then the transcript and the status while it shares. */
  joined(guest: HostGuest): void;
  readonly hook: ChatHook;
  close(): void;
}
