// The destiny picture's painter (config/destiny.json `image`).
/** Paint the whole picture onto a 2D context at its native size. */
export declare const paintDestinyImage: (ctx: CanvasRenderingContext2D) => void;
/** The picture encoded as a PNG blob. */
export declare const destinyImageBlob: () => Promise<Blob>;
