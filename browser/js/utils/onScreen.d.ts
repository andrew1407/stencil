type Box = { left: number; top: number; width: number; height: number };

/** True when an ancestor's overflow cuts the client rect `r` of `el` away whole. */
export declare function clippedAway(el: Element, r: { left: number; top: number; right: number; bottom: number }): boolean;
/** False for an element inside a folded, faded-out, hidden or off-window host; its own veil does not count. */
export declare function isSeen(el: Element | null | undefined, r?: Box): boolean;
