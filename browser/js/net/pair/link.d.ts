// The link every pairing body implements, and the in-memory loopback pair
// (contracts/pair/pair-contract.md §2).

export declare class PairLink {
  constructor(opts: { maxChunk: number; kind: string });
  readonly maxChunk: number;
  /** 'loopback' · 'rtc'. */
  readonly kind: string;
  readonly closed: boolean;
  closeCode: string;
  /** A host's guest link: that guest's verification code. */
  verification: string;
  readonly bufferedAmount: number;
  readonly listenerCount: number;
  onMessage(cb: (bytes: Uint8Array) => void): () => void;
  onClose(cb: (code: string) => void): () => void;
  /** A body hands one inbound message to the listeners. */
  deliver(bytes: Uint8Array): void;
  /** A body's one end of the link: every listener told once, then dropped. */
  ended(code?: string): void;
  drained(): Promise<void>;
  send(bytes: Uint8Array): void;
  close(code?: string): void;
}
export declare const loopbackPair: (opts?: { maxChunk?: number }) => [PairLink, PairLink];
