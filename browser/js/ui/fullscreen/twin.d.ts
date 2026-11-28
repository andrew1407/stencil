/** The child-index path from `root` down to `el`; null when `el` is not under it. */
export declare const pathIn: (root: Element, el: Element) => number[] | null;
/** The element `path` names under `root`, or null. */
export declare const follow: (root: Element | null, path: number[] | null) => Element | null;
/** The fullscreen strip's copy standing in for a hidden live toolbar control; `el` itself otherwise. */
export declare const onScreenTwin: <T extends Element | null | undefined>(el: T) => T;
/** Hands the live icon's popover gestures (double-click, right-click, long press, Alt glide) to its copy. */
export declare const relayPopoverGestures: (copy: Element | null, live: Element | null) => void;
/** Each copied dropdown face opens the live list (placed at the copy). */
export declare const relayDropdowns: (copyRoot: ParentNode, liveRoot: Element) => void;
