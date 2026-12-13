// Shapes for popup/assistant/pictures/clipProbe.js — a reply clip's frame size and timeline, or
// null when this browser cannot play it (llm-chat.md §14.6).
import type { ChatImage } from '../../../llm/client.js';

export interface ClipProbe { width: number; height: number; seconds: number; delays?: number[]; }
export declare const bytesOf: (b64: string) => Uint8Array;
export declare const probeClip: (clip: ChatImage, deps?: {
  doc?: Document; urlApi?: typeof URL; decoderApi?: unknown;
  /** ms a probe may take: a video's first frame, or the whole of a GIF's frame walk. */
  timeoutMs?: number;
  /** px: a GIF whose screen is past it is refused before any frame decodes. */
  maxSide?: number;
  now?: () => number;
}) => Promise<ClipProbe | null>;
