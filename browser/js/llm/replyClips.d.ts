// A reply clip's frame size (llm-chat.md §14.6), measured by playing it; one the browser cannot play rejects.
import type { GifLimits, OpenedGif } from '../core/export/gifFrames.js';

type Size = { width: number; height: number };
/** Rejects a GIF whose screen is past `maxSide` (default replyImages.maxSide) before any frame is decoded, and one not read within the clip timeout. */
export declare const measureGif: (blob: Blob, maxSide?: number,
                                  open?: (blob: Blob, Decoder?: unknown, limits?: GifLimits) => Promise<OpenedGif>) => Promise<Size>;
export declare const measureVideo: (blob: Blob) => Promise<Size>;
/** A GIF through ImageDecoder, an MP4 or WebM through a <video>. */
export declare const measureReplyClip: (blob: Blob, maxSide?: number) => Promise<Size>;
