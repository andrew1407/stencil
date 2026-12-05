// The creed picture's painter (config/creed.json `image`).
/** Paint the whole picture onto a 2D context at its native size. */
export declare const paintCreedImage: (ctx: CanvasRenderingContext2D) => void;
/** The picture encoded as a PNG blob. */
export declare const creedImageBlob: () => Promise<Blob>;
