// The playstencil picture's painter (config/playstencil.json `image`).
/** Paint the whole picture onto a 2D context at its native size. */
export declare const paintPlayStencilImage: (ctx: CanvasRenderingContext2D) => void;
/** The picture encoded as a PNG blob. */
export declare const playStencilImageBlob: () => Promise<Blob>;
