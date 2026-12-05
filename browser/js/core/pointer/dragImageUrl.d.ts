// Pull an image URL out of a cross-page drag's payloads (uri-list / html / plain), name the
// File its fetch becomes (net/mediaFetch.js), and read media Files off a DataTransfer
// synchronously. DOM-free.

export declare const looksLikeImageUrl: (u: unknown) => boolean;
/** The drag's candidate URLs, best first: image-looking ones, then source order; a known host's
    CORS-reachable twin follows the url it was derived from. */
export declare const extractDraggedImageUrls: (read: (mimeType: string) => string | null | undefined) => string[];
/** The first candidate, or ''. `read(type)` may return '' or throw. */
export declare const extractDraggedImageUrl: (read: (mimeType: string) => string | null | undefined) => string;
/** Each url followed by a known host's CORS-reachable twin, when it has one. */
export declare const withHostTwins: (urls: readonly string[]) => string[];
/** The url's host, or the url itself when it does not parse. */
export declare const hostOf: (url: unknown) => string;
/** A readable filename for a fetched drag; data:/blob: URLs get `image.<ext>`. */
export declare const fileNameForUrl: (url: unknown, mime?: string) => string;
export declare const mediaFilesFromData: (dt: DataTransfer | null | undefined) => File[];
