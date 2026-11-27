// The host answering its guests' messages in a shared chat (contracts/pair §6c).
import type { PairController } from '../../net/pair/controller.js';
import type { PeerAttachment } from './controller.js';
import type { PairChatApp } from './pairChat.js';
/** What the host's assistant says to a viewer guest's request (§6c). */
export declare const viewerGuestNote: (name: string) => string;
/** What a guest's turn says for a plan beyond pair.json's `chat.guestOps`. */
export declare const guestOpsNote: (name: string) => string;
/** What a guest's turn says while the host's editor shows a project it does not share. */
export declare const unsharedNote: (name: string) => string;
/** What a guest's turn says when its guest left before the answer landed. */
export declare const goneNote: (name: string) => string;
/** A guest's `by`: its name, marked when it reads as the host's. */
export declare const guestBy: (name: string, hostName: string) => string;
/** One at a time after any turn running; `drop()` as sharing stops, `peersChanged()` as guests come and go. */
export declare const guestTurns: (app: PairChatApp, ctl: PairController, sharing: () => boolean, opts?: {
  prepare?: (images: Array<{ type: string; bytes: Uint8Array }>) => Promise<PeerAttachment[]>;
}) => {
  take(post: { guest: { id: string; name: string }; text: string; images?: Array<{ type: string; bytes: Uint8Array }>; done?: () => void }): void;
  drop(): void;
  peersChanged(): void;
};
