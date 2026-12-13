/** How many thumbnails the cache keeps before it drops the least recently used. */
export declare const REMOTE_THUMB_CAP: number;
/** How many bytes the cached blobs may hold together before the least recently used are dropped. */
export declare const REMOTE_THUMB_BYTES: number;
/** The thumbnail bytes of a server project: its result, else its original, else null (no request). */
export declare const remoteThumbBlob: (conn: { fetchFile(id: string, kind: 'original' | 'result'): Promise<Blob> }, meta: Record<string, unknown>) => Promise<Blob | null>;
/** Drops every cached thumbnail whose server `keep` does not keep (all of them by default). */
export declare const forgetRemoteThumbs: (keep?: (serverUrl: string) => boolean) => void;
/** The number of cached thumbnails. */
export declare const remoteThumbCount: () => number;
/** The bytes the cached, settled thumbnails hold. */
export declare const remoteThumbBytes: () => number;
