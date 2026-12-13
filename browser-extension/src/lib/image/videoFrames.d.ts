/** Frames one video is sampled into when nothing says fewer. */
export declare const VIDEO_FRAME_COUNT: number;
export declare function sampleVideoFrames(blob: Blob, count?: number): Promise<string[]>;
