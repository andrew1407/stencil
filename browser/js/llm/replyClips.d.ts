// A reply clip's frame size (llm-chat.md §14.6), measured by playing it; one the browser cannot play rejects.
import type { OpenedGif } from '../core/export/gifFrames.js';

type Size = { width: number; height: number };
export declare const measureGif: (blob: Blob, open?: (blob: Blob) => Promise<OpenedGif>) => Promise<Size>;
export declare const measureVideo: (blob: Blob) => Promise<Size>;
/** A GIF through ImageDecoder, an MP4 or WebM through a <video>. */
export declare const measureReplyClip: (blob: Blob) => Promise<Size>;
