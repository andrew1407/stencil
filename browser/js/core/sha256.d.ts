// SHA-256: the browser's own digest in a secure context, a plain one elsewhere (http on a network address).
/** The 32-byte digest of `data`, computed here without crypto.subtle. */
export declare const sha256Plain: (data: ArrayBuffer | ArrayBufferView) => Uint8Array;
/** The 32-byte digest of `data`: crypto.subtle's where the page has it, else sha256Plain's. */
export declare const sha256: (data: ArrayBuffer | ArrayBufferView) => Promise<Uint8Array>;
