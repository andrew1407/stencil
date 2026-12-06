// Shapes for popup/assistant/pictures/clipPlayer.js — a reply clip with its scrub bar and Frame
// field kept in step, paused until played (llm-chat.md §14.6), and its frame on screen as a still PNG picture.
import type { ClipMedia, ClipMediaDeps } from './clipMedia.js';
import type { ReplyPicture } from './view.js';

export interface ClipPlayer { still(): Promise<ReplyPicture>; dispose(): void; }
export declare const createClipSync: (opts: {
  media: ClipMedia; scrub: HTMLInputElement; field: HTMLInputElement; play?: HTMLButtonElement | null;
  raf?(fn: () => void): number; caf?(id: number): void;
}) => { last: number; onState(): void; frameNow(): number; dispose(): void };
export declare const mountClip: (fig: Element, clip: ReplyPicture, opts: {
  makeMedia(clip: ReplyPicture, deps: ClipMediaDeps): ClipMedia;
  doc?: Document; raf?(fn: () => void): number; caf?(id: number): void;
}) => ClipPlayer;
