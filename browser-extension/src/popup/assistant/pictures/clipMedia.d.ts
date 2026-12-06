// Shapes for popup/assistant/pictures/clipMedia.js — a reply clip's player: a <video> for
// MP4/WebM, a GIF through ImageDecoder onto a canvas, one shape for both (llm-chat.md §14.6).
import type { ReplyPicture } from './view.js';

/** A playing clip: time in seconds, the frame on screen, and dispose to give back what it took. */
export interface ClipMedia {
  el: HTMLElement;
  seconds: number;
  readonly paused: boolean;
  readonly time: number;
  play(): void;
  pause(): void;
  seek(seconds: number): void;
  /** The frame on screen; a decoded frame is closed by the caller. */
  frame(): Promise<CanvasImageSource & { close?(): void }>;
  dispose(): void;
}
export interface ClipMediaDeps { doc?: Document; urlApi?: typeof URL; decoderApi?: unknown; now?(): number; onState?(): void; }
export declare const videoMedia: (clip: ReplyPicture, deps?: ClipMediaDeps) => ClipMedia;
export declare const gifMedia: (clip: ReplyPicture, deps?: ClipMediaDeps) => ClipMedia;
export declare const clipMedia: (clip: ReplyPicture, deps?: ClipMediaDeps) => ClipMedia;
