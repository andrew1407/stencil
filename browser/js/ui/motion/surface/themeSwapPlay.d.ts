// The theme, accent and skin swap: `apply` writes the new look inside a View Transition whose flood is the motion
// mode's own (a wipe, a pour, Neon's light, the particle modes' ragged ring).

/** Worn by <html> while Sliding's pour plays the swap. */
export declare const SWAP_GENIE_CLASS: string;
/** Worn by <html> while Neon's light plays the swap. */
export declare const SWAP_NEON_CLASS: string;

/** A client point (px) the flood starts from; a function is asked again once `apply` has written. */
export type SwapOrigin = { x: number; y: number } | null | (() => { x: number; y: number } | null);

/** Runs `apply` under the flood out of `origin` (the viewport's centre when null). `fromTop`: an accent change,
 *  poured down from the top; `mode`: the motion the flood plays when `apply` itself changes it. */
export declare function themeSwap(apply: () => void, origin?: SwapOrigin,
                                  opts?: { fromTop?: boolean; mode?: string | null }): void;
/** Runs `write` inside the swap that has started and not yet captured the page, so it lands in the flood's new look;
 *  with none pending, at once. */
export declare function joinSwap(write: () => void): void;
/** The centre of the element with this id while it is on screen, or null. */
export declare function originOfId(id: string): { x: number; y: number } | null;
/** The element's centre in client px; null when it is unlaid, clipped away, hidden or off-screen. */
export declare function originOf(el: Element | null | undefined): { x: number; y: number } | null;
