// A GIF played as a video (llm-chat.md §14.6): a <canvas> answering the <video> calls the frame scrub
// and the Open-Image preview make.
import type { OpenedGif } from '../../core/export/gifFrames.js';

export interface GifPlayer extends HTMLCanvasElement {
  readonly duration: number;
  currentTime: number;
  readonly readyState: number;
  readonly videoWidth: number;
  readonly videoHeight: number;
  readonly paused: boolean;
  loop: boolean;
  autoplay: boolean;
  play(): Promise<void>;
  pause(): void;
  /** Decodes `blob`, paints frame 0, fires loadeddata (or error) and plays when autoplay is set. */
  loadBlob(blob: Blob): Promise<void>;
  /** Stops and closes the decoder. */
  unload(): void;
}

export declare const createGifPlayer: (opts?: {
  canvas?: HTMLCanvasElement;
  open?: (blob: Blob) => Promise<OpenedGif>;
  setTimer?: (fn: () => void, ms: number) => unknown;
  clearTimer?: (t: unknown) => void;
}) => GifPlayer;
