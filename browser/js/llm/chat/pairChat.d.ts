import type { PairController } from '../../net/pair/controller.js';
import type { PeerAttachment } from './controller.js';
/** What a viewer guest's own assistant turn says instead of changing the host's project (contracts/pair §6b). */
export declare const viewerOwnNote: (host: string) => string;
/** The pairing's shared chat over the app's transcript (§6c); returns its dispose, which puts a guest's own transcript back. */
export interface PairChatApp {
  storage?: { activeId?: string | null };
  activeProjectId?: string | number | null;
  remoteLink?: { address?: string } | null;
  chatPersistence?: { hold(on: boolean): boolean; projectOpened(id: string | null): Promise<void> };
}
/** `probe`, `prepare` (a guest's posted pictures as its turn's attachments) and `budget` (bytes a guest holds) are test seams. */
export declare const wirePairChat: (app: PairChatApp, ctl: PairController, opts?: {
  probe?: () => Promise<{ ok?: boolean } | null>;
  prepare?: (images: Array<{ type: string; bytes: Uint8Array }>) => Promise<PeerAttachment[]>;
  budget?: number;
}) => () => void;
