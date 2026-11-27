import type { PairChatEntry } from './chat.js';
// The guest's end of a pairing: fetch and WebSocket look-alikes over a link for ServerConnection.
import type { PairLink } from './link.js';
import type { PairFocus } from './host/guests.js';
import type { Caps } from './frames.js';
import type { Timing } from './endpoint.js';

export declare class PairGuest {
  /** `own`: the host's own guest, its answers held uncapped (§4). */
  constructor(link: PairLink, opts?: { name?: string; clientId?: string; secret?: string; timing?: Partial<Timing>; caps?: Partial<Caps>; own?: boolean });
  welcome: { name: string; linkId: string } | null;
  /** The host's pair address, once welcomed. */
  address: string;
  readonly closed: boolean;
  readonly pendingCount: number;
  readonly socketCount: number;
  fetchImpl: (url: string, init?: RequestInit) => Promise<Response>;
  WebSocketImpl: { new (url: string): EventTarget & { send(data: string): void; close(): void } };
  onClose(cb: (code: string) => void): () => void;
  /** The host's editor (contract §6a): projectId null while it shows none. */
  onFocus(cb: (focus: PairFocus) => void): () => void;
  /** What the host lets this guest do (contract §6b), from the welcome on. */
  access: 'edit' | 'view';
  /** The host changed this guest's access. */
  onAccess(cb: (access: 'edit' | 'view') => void): () => void;
  /** The host's shared chat (§6c), validated. */
  onChat(cb: (c: { on: boolean } | { entry: PairChatEntry }) => void): () => void;
  /** The host's welcome; rejects with a PairError carrying the bye's code. */
  open(): Promise<{ name: string; linkId: string }>;
  close(code?: string): void;
}
