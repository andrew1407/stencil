/** The keyword-chip dust spec every row here flies on (tiles.js CHIP_*). */
export declare const CHIP_DUST: Readonly<Record<string, unknown>>;

/** A Projects row's dust spec (a leave on DISINTEGRATE_MS, a gather on ROW_ARRIVE_MS): a window's own items. */
export declare const ITEM_DUST: Readonly<Record<string, unknown>>;

/** A row's cloud: its grid and clocks, and the hooks a window's own rows add. */
export interface DustRowRecipe {
  ms?: number;
  /** A forming cloud's clock (ms); `ms` when absent. */
  gatherMs?: number;
  /** The recipe's own Sliding flight (the pairing rows pour through their list's edge), null to take the shared one;
   *  a leave's number holds the slot open that long (ms) before it folds. */
  fly?: (el: HTMLElement, show: boolean) => Animation | number | true | null;
  /** The element the motes stay inside (a window), null for none. */
  clip?: (el: HTMLElement) => Element | null;
  /** The box the cloud covers (a list's labels), null for `dustEl`'s. */
  box?: (el: HTMLElement) => DOMRectReadOnly | { left: number; top: number; width: number; height: number } | null;
  [grid: string]: unknown;
}

/** `(show, animate)` — a row that slides its own height open/shut under its cloud. */
export declare const makeDustRow: (
  el: HTMLElement,
  display?: string,
  dustEl?: () => HTMLElement,
  recipe?: Readonly<DustRowRecipe>,
) => (show: boolean, animate?: boolean) => void;

/** `(show, animate)` — the same cloud for an inline control, with no height to collapse. */
export declare const makeDustToggle: (
  el: HTMLElement,
  display?: string,
) => (show: boolean, animate?: boolean) => void;

/** Sliding / Transition's own flight of `el` in or out (no cloud); null in any other mode. */
export declare const modeFlight: (el: HTMLElement, show: boolean, ms?: number) => Animation | null;

/** Drops the flight `modeFlight` left holding on `el`. */
export declare const cancelModeFlight: (el: HTMLElement) => void;
