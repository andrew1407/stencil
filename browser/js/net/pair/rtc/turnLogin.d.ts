// The TURN relay's session-held login (contracts/pair §8).
export interface TurnLogin { url: string; username: string; credential: string; expiresAt: number; }
export declare const TURN_LOGIN_ITEM: string;
export declare const TURN_LOGIN_TTL_MS: number;
export declare const forgetTurnLogin: () => void;
/** The held login, or null once it expired or was never set. */
export declare const readTurnLogin: (now?: number) => TurnLogin | null;
/** Holds it for the TTL and returns the expiry; 0 when a part is missing (nothing is held then). */
export declare const setTurnLogin: (login?: { url?: string; username?: string; credential?: string }, now?: number) => number;
