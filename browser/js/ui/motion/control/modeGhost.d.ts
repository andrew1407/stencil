/** Sliding's group flight: `el`'s picture slides whole in or out along its axis inside `r`, `el` hidden under it (`live`: clear, still clickable); false when nothing plays. */
export declare function slideGhost(el: HTMLElement | null | undefined, r: { left: number; top: number; width: number; height: number } | null | undefined,
                                   opts: { opening: boolean; vertical?: boolean; ms: number; live?: boolean }): boolean;
/** Drops `el`'s slide in flight, its picture gone and the group shown again. */
export declare function settleSlideGhost(el: HTMLElement | null | undefined): void;
/** Transition's grow in place (`show`) or shrink out of it over `ms` (unscaled); `done` as it lands or the next one cuts it short. */
export declare const growInPlace: (el: HTMLElement, show: boolean, ms: number, done?: (() => void) | null) => boolean;
/** Plays `el` in (`show`) or out of its slot under the motion in force (`brisk`: its dust at a hover's pace); false where nothing plays. */
export declare function revealInPlace(el: HTMLElement | null | undefined, show: boolean, opts?: { brisk?: boolean }): boolean;
