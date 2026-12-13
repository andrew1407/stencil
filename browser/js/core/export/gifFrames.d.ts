// A GIF played as a video (llm-chat.md §14.6): its delays as the timeline, its frames from ImageDecoder.

export interface GifTimeline {
  /** Each frame's start, in seconds. */
  starts: number[];
  /** The delays added up, in seconds. */
  duration: number;
}

export interface OpenedGif {
  width: number;
  height: number;
  frameCount: number;
  timeline: GifTimeline;
  /** Frame `i` composited; the caller closes it. */
  frame: (i: number) => Promise<VideoFrame>;
  /** Closes the decoder. */
  close: () => void;
}

export declare const isGifFile: (file: { type?: string; name?: string } | null | undefined) => boolean;
export declare const isGifUrl: (url: unknown) => boolean;
/** A delay of 10 ms or less counts as 100 ms, as browsers play it. */
export declare const gifTimeline: (delaysMs?: number[]) => GifTimeline;
/** The frame index on screen at `seconds`, clamped to the timeline. */
export declare const gifFrameAt: (timeline: Partial<GifTimeline> | undefined, seconds?: number) => number;
/** A GIF's logical screen, read off its header; zeros for bytes that are no GIF. */
export declare const gifScreen: (data: ArrayBuffer) => { width: number; height: number };
/** What bounds an open: the screen sizes refused before any decode (default: the editor's decoded-pixel cap), and the ms the frame walk may take (default: no limit). */
export interface GifLimits {
  tooLarge?: (width: number, height: number) => boolean;
  budgetMs?: number;
  now?: () => number;
}
/** Throws where the browser has no ImageDecoder, the bytes are no GIF, its screen is past the limit, or the walk outlasts its budget. */
export declare const openGif: (blob: Blob, Decoder?: unknown, limits?: GifLimits) => Promise<OpenedGif>;
/** The frame at `seconds` as a PNG File with the GIF's base name. */
export declare const gifFrameFile: (file: File, seconds?: number, Decoder?: unknown) => Promise<File>;
