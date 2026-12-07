// The feelstencil picture's painter (config/feelstencil.json `image`).
/** Paint the whole picture onto a 2D context at its native size. */
export declare const paintFeelStencilImage: (ctx: CanvasRenderingContext2D) => void;
/** The picture encoded as a PNG blob. */
export declare const feelStencilImageBlob: () => Promise<Blob>;
