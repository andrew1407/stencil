/** The key a remote project meta carries (`remote: true`) once tagged. */
export declare const REMOTE_FLAG: string;

/** True for a loopback host, where plaintext http never leaves the machine. */
export declare function isLoopbackHost(host: string): boolean;

/** Canonical origin for a user-typed address; throws on one that cannot be a server URL. */
export declare function normalizeUrl(raw: string): string;

/** Split an invite link into { url, token }, or null when it is not one. */
export declare function parseInviteUrl(raw: string): { url: string; token: string } | null;

/** The shareable invite link for a server URL + token. */
export declare function buildInviteUrl(url: string, token: string): string;

/** True when an origin is plaintext http to a host that is not loopback. */
export declare function isInsecureRemote(origin: string): boolean;

/** The /ws endpoint for an http(s) origin. */
export declare function wsUrl(origin: string): string;

/** 401/403 — the credential was refused, as opposed to the server being absent. */
export declare function isAuthStatus(status: number): boolean;
export declare function isRedirect(resp: { type?: string; status: number }): boolean;

/** The same question asked of a thrown REST error. */
export declare function isExpiredSession(err: unknown): boolean;

/** A paired host's pseudo-origin for its link id; throws on an id outside `address.linkIdPattern`. */
export declare function pairAddress(linkId: string): string;
/** True for `https://<linkId>.pair.invalid` — an address no request may leave the machine for. */
export declare function isPairAddress(url: unknown): boolean;
/** The one error an all-failed connect throws: a lone failure as it stands, several joined (`expired` only if all were). */
/** The error a caller gets for dialling or dropping a pairing's address itself (contracts/pair §7). */
export declare const pairRefusal: (url: string) => Error;
export declare const allFailed: (failures: unknown[]) => Error & { expired?: boolean; errors?: unknown[] };
/** A connection as the saved set keeps it; `expired` flags a refusal unless a `saved` credential rides along. */
export declare const savedEntry: (
  c: { url: string; credential?: string; credentialKind?: string; persisted?: { token: string; kind?: string } },
  expired: boolean,
) => { url: string; token: string; kind?: 'admin'; expired?: true };
