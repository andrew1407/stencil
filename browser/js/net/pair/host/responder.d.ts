// The host's answer to a tunnelled request: the server's route subset (contracts/pair §6).
import type { PairHostStore } from './store.js';

export interface TunnelRequest { method: string; path: string; query: string; headers: Record<string, string>; body: Uint8Array; }
export interface TunnelResponse { status: number; headers: Record<string, string>; body: Uint8Array; }
/** What a `view` guest may ask (§6b): a read, its token, a message to the shared chat. */
export declare const viewerMay: (head: { method: string; path: string }) => boolean;
export declare const contentTypeForExt: (ext: string) => string;
/** `token.prefix` + random hex. */
export declare const randomToken: () => string;
/** The host's shared chat (§6c): whether it shares, how many guests' messages wait (429 at `caps.maxChatPending`), and one more. */
export interface PairChatHook { shared(): boolean; waiting?(): number; post(guest: { id: string; name: string; access?: string }, text: string): void; }
/** `guest.tokens` holds the tokens this link minted; `chat` answers `POST /pair/chat` (none: 409 `chatOff`). */
export declare const respond: (store: PairHostStore, guest: { tokens: Set<string> }, req: TunnelRequest, chat?: PairChatHook | null, hooks?: { removed?: (projectId: string, kind: string) => void }) => Promise<TunnelResponse>;
