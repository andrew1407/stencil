// The empty canvas's "＋ Blank image" card arriving when a picture leaves, in the interface's motion.
/** The card's motes landing, ms (particle modes). */
export declare const IDLE_GATHER_MS: number;
/** The card's rim traced in, ms (Neon). */
export declare const IDLE_NEON_MS: number;
/** Plays the card's arrival in the current motion mode — gathered, slid, traced in neon or grown — unless motion is off. */
export declare const arriveIdleCard: (wrap?: HTMLElement | null) => void;
/** The class that keeps the card out of sight while a picture leaves. */
export declare const HELD_CLASS: string;
/** Holds the card out of sight (`on`) or lets it be seen again without an arrival. */
export declare const holdIdleCard: (on: boolean, wrap?: HTMLElement | null) => void;
/** True while a leaving picture holds the card. */
export declare const idleCardHeld: (wrap?: HTMLElement | null) => boolean;
