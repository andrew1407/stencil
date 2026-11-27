/** `n` characters of a–z0–9, each equally likely, from crypto.getRandomValues. */
export declare const randomChars: (n: number) => string;
/** `bytes` random bytes as lowercase hex. */
export declare const randomHex: (bytes: number) => string;
/** Bytes, a buffer or a view, as lowercase hex. */
export declare const hexOf: (bytes: ArrayBuffer | ArrayBufferView) => string;
