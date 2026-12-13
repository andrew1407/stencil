// One side of a link speaking frames: chunked sends, capped receives, pings, idle and bye.
import type { PairLink } from './link.js';
import type { Caps, FrameType, PairMessage, RequestHead } from './frames.js';

export interface Timing { pingIntervalMs: number; idleTimeoutMs: number; helloTimeoutMs: number; requestTimeoutMs: number; gatherTimeoutMs: number; }
export declare const TIMING: Timing;
/** The frames of one message, made one at a time; `bytes` is the message, or its pieces end to end (never joined). */
export declare const messageFrames: (type: FrameType, stream: number, bytes: Uint8Array | Uint8Array[], maxChunk: number) => Generator<Uint8Array, void, void>;
export declare const chunkMessage: (type: FrameType, stream: number, bytes: Uint8Array | Uint8Array[], maxChunk: number) => Uint8Array[];
/** Compact JSON as UTF-8; a lone surrogate in any string becomes U+FFFD. */
export declare const jsonBytes: (obj: unknown) => Uint8Array;
/** A stream body as its two pieces: the u32 head length with the head, then the body itself. */
export declare const streamParts: (head: string | object, body?: Uint8Array) => [Uint8Array, Uint8Array];
export declare class PairEndpoint {
  constructor(link: PairLink, opts: {
    role: 'host' | 'guest'; caps?: Partial<Caps>; timing?: Partial<Timing>;
    awaiting?: (stream: number) => boolean;
    admitted?: () => boolean;
    progress?: (stream: number) => void;
    /** A host's: false drops that request's body unbuffered (contract §4). */
    wanted?: (head: RequestHead) => boolean;
    /** Hears what the link's unfinished laned messages hold; throws to refuse (Reassembler). */
    hold?: (delta: number, held: number) => void;
    /** A guest's: the most the response body on `stream` may hold, under caps.maxBodyBytes (§4). */
    bodyCap?: (stream: number) => number;
    /** Bytes of waiting outgoing messages past which the link closes `idle` (§4). */
    backlogCap?: number;
    onMessage: (m: PairMessage) => void; onClose?: (code: string) => void;
  });
  readonly role: 'host' | 'guest';
  readonly closed: boolean;
  readonly link: PairLink;
  /** Cancelled streams whose FIN has not arrived. */
  readonly dropping: number;
  /** Bytes of queued messages not yet on the link. */
  readonly backlog: number;
  sendJson(type: FrameType, stream: number, obj: object): Promise<void>;
  /** Once `cancelled()` is true, one empty FIN frame ends the stream in place of the rest. */
  /** `sent()` runs in the turn the last frame leaves, before the peer can answer it. */
  sendBody(type: FrameType, stream: number, head: object, body?: Uint8Array, opts?: { cancelled?: () => boolean; sent?: () => void }): Promise<void>;
  sendEmpty(type: FrameType, stream: number): Promise<void>;
  /** Drops what arrives of `stream`'s answer from here, then sends the cancel. */
  cancel(stream: number): Promise<void>;
  /** A best-effort bye, then the link closed with `code`. */
  close(code?: string, message?: string): void;
}
