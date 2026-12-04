// Neon's show and hide for a control or a group: its rim traced in light, the control wiped in behind it.
import type { NeonLook } from '../genie/neon.js';
import type { Arc } from '../genie/neonRim.js';
/** One frame at `t` (0–1) of a show (`on`) or a hide over the box `r`, in canvas coordinates; `arms` are `r`'s (neonRim.js rimArms). */
export declare function paintRevealNeon(ctx: CanvasRenderingContext2D, r: { x: number; y: number; w: number; h: number },
                                        on: boolean, t: number, look: NeonLook, radius?: number, arms?: [Arc, Arc]): void;
/** Width eases for a group led out of (and back into) its opener. */
export declare const NEON_GROW_EASE: string;
export declare const NEON_FOLD_EASE: string;
/** The open windows that do not hold `el`. */
export declare const windowsOver: (el: Element) => Element[];
/** Plays over `el` (its box `r` when measured before a change hid it); false where nothing can paint. */
export declare function neonReveal(el: Element, on: boolean,
                                   opts?: { ms?: number; r?: { left: number; top: number; width: number; height: number } | null; live?: boolean; whole?: boolean; from?: Element | null }): boolean;
/** Clearance (px) between a whole-framed badge's box and its rim. */
export declare const RIM_GAP_PX: number;
type PageBox = { left: number; top: number; width: number; height: number };
/** The rim's page box over the current box `c` (null: not followed): `whole`, `b`'s full size plus RIM_GAP_PX all round; else the sliding slot inside `b`. */
export declare const rimBox: (b: PageBox, c: PageBox | null, whole: boolean) => PageBox;
/** Whether a light can play over `el` at all: motion on, a page to paint on, a frame clock. */
export declare const canLight: (el: Element | null | undefined) => boolean;
/** `el`'s one light over the page box `area` for `ms` at `z`, any light still over it stopped first; false where none can play. */
export declare function lightOver(el: Element, area: { left: number; top: number; w: number; h: number }, className: string,
                                  z: number, ms: number,
                                  paint: (ctx: CanvasRenderingContext2D, t: number, stage: HTMLCanvasElement) => void,
                                  done?: (() => void) | null): boolean;
/** The z-index a light over `el` plays at: over the page, under any open window that does not hold it. */
export declare const levelFor: (el: Element) => number;
/** The page box from (left, top) to (right, bottom) with `pad` px all round. */
export declare const padded: (left: number, top: number, right: number, bottom: number, pad: number) =>
  { left: number; top: number; w: number; h: number };
