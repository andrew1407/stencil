// Shapes for popup/assistant/pictures/clipProbe.js — a reply clip's frame size and timeline, or
// null when this browser cannot play it (llm-chat.md §14.6).
import type { ChatImage } from '../../../llm/client.js';

export interface ClipProbe { width: number; height: number; seconds: number; delays?: number[]; }
export declare const bytesOf: (b64: string) => Uint8Array;
export declare const probeClip: (clip: ChatImage, deps?: {
  doc?: Document; urlApi?: typeof URL; decoderApi?: unknown; timeoutMs?: number;
}) => Promise<ClipProbe | null>;
