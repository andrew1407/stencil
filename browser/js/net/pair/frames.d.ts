// The pairing wire as it arrives: frames, a peer's JSON under the depth cap, and the capped reassembler
// (contracts/pair/pair-contract.md §3–§4).

export type FrameType = 'hello' | 'welcome' | 'bye' | 'request' | 'response' | 'event' | 'cancel' | 'ping' | 'pong';
export interface Caps { maxFrameBytes: number; maxJsonBytes: number; maxJsonDepth: number; maxHeadBytes: number; maxBodyBytes: number; maxStreams: number; maxGuests: number; maxNameChars: number; maxGuestBytes: number; }
export interface Frame { type: FrameType; stream: number; fin: boolean; payload: Uint8Array; }
export interface RequestHead { method: string; path: string; query: string; headers: Record<string, string>; }
export interface ResponseHead { status: number; headers: Record<string, string>; }
/** A whole message: `json` for hello/welcome/bye/event, `head` + `body` for a request or response. */
export interface PairMessage { type: FrameType; stream: number; json?: Record<string, unknown>; head?: RequestHead & ResponseHead; body?: Uint8Array; /** A request whose body the host dropped (§4). */ dropped?: boolean; }

export declare const TYPES: Record<FrameType, number>;
export declare const CAPS: Caps;
export declare const HEADER_BYTES: number;
/** `code` is one of pair.json's closeCodes. */
export declare class PairError extends Error { constructor(code: string, message?: string); code: string; }
/** A frame of `length` payload bytes, its header filled and its payload zero. */
export declare const frameOf: (type: FrameType, stream: number, fin: boolean, length: number) => Uint8Array;
export declare const encodeFrame: (frame: { type: FrameType; stream?: number; fin?: boolean; payload?: Uint8Array }) => Uint8Array;
export declare const decodeFrame: (bytes: Uint8Array | ArrayBuffer, caps?: Caps) => Frame;
/** Whether JSON bytes nest deeper than `max` (each `[` or `{` outside a string one level). */
export declare const jsonOverCaps: (bytes: Uint8Array, caps?: { maxJsonDepth: number; maxJsonValues: number }) => boolean;
/** A peer's UTF-8 JSON as an object, or null: not UTF-8, not JSON, not an object, or nested past `maxDepth`. */
export declare const parseJsonObject: (bytes: Uint8Array, caps?: { maxJsonDepth: number; maxJsonValues: number }) => Record<string, unknown> | null;
/** The pieces end to end, in one new buffer. */
export declare const concat: (parts: Uint8Array[], total?: number) => Uint8Array;
export declare class Reassembler {
  /** `wanted(head)`: false drops that request's body unbuffered; `hold(delta, held)` hears what unfinished laned
   * messages hold and throws to refuse (default: past `caps.maxGuestBytes`, `bodyTooLarge`). */
  constructor(opts: { role: 'host' | 'guest'; caps?: Partial<Caps>; awaiting?: (stream: number) => boolean; admitted?: () => boolean; progress?: (stream: number) => void; wanted?: (head: RequestHead) => boolean; hold?: (delta: number, held: number) => void; bodyCap?: (stream: number) => number });
  forget(stream: number): void;
  /** Cancelled streams whose FIN has not arrived. */
  readonly dropping: number;
  /** The message this frame completed, or null; throws PairError on any violation. */
  push(bytes: Uint8Array | ArrayBuffer): PairMessage | null;
}
