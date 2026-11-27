/** A row's motion recipe: its cloud, its edge flight and the area it dusts. */
export type RowRecipe = Readonly<Record<string, unknown>>;
/** Guests by code's recipe: the pairing rows' motion, 1.5x quicker. */
export declare const GUEST_ROW: RowRecipe;
/** How long a leaving row of `recipe` holds its slot before it folds: its edge flight, or 0 in a dust mode. */
export declare const leaveHoldMs: (recipe?: RowRecipe) => number;
/** A band control shown or hidden on the motion mode (Sliding through the window's right edge); hidden, it takes no room. */
export declare const showControl: (el: HTMLElement | null | undefined, show: boolean, animate?: boolean) => void;
/** Shows or hides `el` as a row: animated on the motion mode in force, or straight into its state when `animate` is false. */
export declare const showRow: (el: HTMLElement | null | undefined, show: boolean, animate?: boolean, display?: string, recipe?: RowRecipe) => void;
/** Removes `el`, leaving as a Projects row does when `animate` is true. */
export declare const removeRow: (el: HTMLElement | null | undefined, animate?: boolean, recipe?: RowRecipe) => Promise<void>;
/** How much quicker a fold's body forms than a row; it leaves at a row's pace. */
export declare const FOLD_OPEN_PACE: number;
/** An accordion body: opens and shuts on the motion mode in force, as a row does; snaps without `animate` or under motion None. */
export declare const slideFold: (el: HTMLElement | null | undefined, open: boolean, animate?: boolean) => void;
/** A section folded under its header button, shut at each opening; `redraw(animate)` runs after a click. */
export declare const wireFold: (btn: HTMLElement, body: HTMLElement, redraw: (animate: boolean) => void) => {
  /** `aria-expanded` and the body's slide as the fold stands; `shown` false keeps the body shut whatever the fold. */
  sync(animate: boolean, shown?: boolean): void;
  /** The next opening starts shut. */
  collapse(): void;
};
