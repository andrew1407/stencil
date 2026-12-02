// The retrowave picture's painter (config/retrowave.json `image`).
/** Paint the whole picture onto a 2D context at its native size. */
export declare const paintRetrowaveImage: (ctx: CanvasRenderingContext2D) => void;
/** The picture encoded as a PNG blob. */
export declare const retrowaveImageBlob: () => Promise<Blob>;
