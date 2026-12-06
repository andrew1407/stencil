// Shapes for popup/assistant/pictures/clipTimeline.js — a reply clip's frame arithmetic at the
// Open Image dialog's 30 frames per second (llm-chat.md §14.6), a GIF's timeline from its delays.

export declare const CLIP_FPS: number;
/** A GIF delay as browsers play it: 10 ms or less counts as 100 ms. */
export declare const gifDelayMs: (ms: number) => number;
export declare const lastFrameOf: (seconds: number) => number;
export declare const frameOfSeconds: (seconds: number, last: number) => number;
export declare const secondsOfFrame: (frame: number) => number;
export interface GifTimeline { starts: number[]; totalMs: number; }
export declare const gifTimeline: (delaysMs?: number[]) => GifTimeline;
export declare const gifFrameAt: (timeline: GifTimeline, ms: number) => number;
