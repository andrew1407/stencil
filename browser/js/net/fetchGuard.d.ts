/** The schemes a guarded fetch will issue: http(s), plus the two local-byte URLs. */
export declare const FETCHABLE_SCHEMES: string[];

/** True when a URL's scheme is in FETCHABLE_SCHEMES. */
export declare function isFetchable(url: unknown): boolean;

/** Scheme-checked fetch, always bounded by NET_TIMEOUT_MS; a caller's `init.signal` can abort it sooner. */
export declare function guardedFetch(url: string, init?: RequestInit): Promise<Response>;

/** A guarded fetch's body as a Blob, read through the shared size cap. */
export declare function fetchBlob(url: string, init?: RequestInit): Promise<Blob>;
