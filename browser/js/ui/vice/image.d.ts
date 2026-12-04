// The vice picture (config/vice.json `image`).
/** Where the shipped city map is served. */
export declare const MAP_URL: string;
/** The fallback page: the map's sea at its size. */
export declare const paintViceSea: (ctx: CanvasRenderingContext2D) => void;
/** The map as a blob, or the plain sea page where it cannot be fetched. */
export declare const viceImageBlob: (fetcher?: typeof fetch) => Promise<Blob>;
