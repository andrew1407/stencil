// A control group or bar revealed and hidden: the slot's slide, the dust or the mode's own flight.
export declare const REVEAL_GROUP_IN_MS: number;
export declare const REVEAL_GROUP_OUT_MS: number;
export declare const BAR_CLOSING_CLASS: string;
export declare const BAR_HELD_CLASS: string;
/** Closes a bar's slot over `ms` from its held height; false when it hid at once. */
export declare const closeBarSlot: (el: HTMLElement, ms: number, opts?: { setTimer?: typeof setTimeout }) => boolean;
/** Shows the bar at once while `want()` holds, or closes its slot after its controls leave; true when it just appeared. */
export declare const revealBar: (el: HTMLElement | null | undefined, want: () => boolean,
  opts?: { display?: string; ms?: number; setTimer?: typeof setTimeout }) => boolean;
/** Reveal or hide a group; true when a flight (dust, slide or grow) played. */
export declare function revealControls(el: HTMLElement | null | undefined, show: boolean, display?: string,
  opts?: { vertical?: boolean | null; dust?: boolean; ms?: number; from?: Element | null; whole?: boolean }): boolean;
/** Swap a control's text between two mark flights; `apply` runs between them. */
export declare function markSwap(el: HTMLElement, apply: () => void,
  opts?: { ms?: number; outMs?: number; paint?: unknown }): boolean;
/** Runs `fn` once no group slides inside `inside` (page-wide: none slides and no row is held), at once if so; the cancel. */
export declare const whenRevealsLand: (fn: () => void, inside?: Element | null) => () => void;
