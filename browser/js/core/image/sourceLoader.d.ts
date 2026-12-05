// The bytes half of the Open-Image dialog: turn a video into a captured still frame. No DOM —
// the dialog passes the chosen frame index in.

/** A video File becomes its captured frame; an image passes through untouched. */
export declare const toFrameIfVideo: (file: File, frameIndex?: number) => Promise<File>;
