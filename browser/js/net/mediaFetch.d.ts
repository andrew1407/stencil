// A user-named media URL fetched into a File: the Open-Image URL field through the fetch guard,
// a cross-page drag by a CORS fetch under the same deadline, each body read through the size cap.

/** Same-origin / data: / CORS-enabled only; rejects with `HTTP <status>` on a failed fetch. */
export declare const fetchUrlToFile: (url: string, init?: RequestInit) => Promise<File>;
/** Fetch a dragged URL into a File; rejects with the message the callers surface. */
export declare const fetchDraggedMediaFile: (url: string, opts?: { accept?: RegExp }) => Promise<File>;
/** The first candidate (twins included) that answers with an accepted type; rejects naming the
    count tried and the first failure's host. */
export declare const fetchFirstDraggedMediaFile: (urls: string | string[], opts?: { accept?: RegExp }) => Promise<File>;
