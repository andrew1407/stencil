// The tab-to-tab hand-off for a `#stencil=` payload longer than a URL can carry.

/** The longest launch URL opened as-is, `LAUNCH.fragmentMaxChars` (config/constants.json). */
export declare const FRAGMENT_MAX: number;
/** ms an offer is held for its tab to claim. */
export declare const OFFER_TTL_MS: number;
/** ms a claim waits for the offering tab's answer. */
export declare const CLAIM_TIMEOUT_MS: number;
/** Holds `payload` for one claim; its token, or null without BroadcastChannel. */
export declare const offerHandoff: (payload: object, ttlMs?: number) => string | null;
/** Offers not yet claimed or evicted. */
export declare const pendingOffers: () => number;
/** The new-tab URL for `payload`: the plain fragment, a hand-off token, or null when neither fits. */
export declare const launchUrlFor: (base: string, payload: { incognito?: boolean } & object) => string | null;
/** The offered payload, or null on timeout. */
export declare const claimHandoff: (token: string, timeoutMs?: number) => Promise<object | null>;
