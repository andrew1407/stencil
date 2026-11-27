/** Runs `work` with `btn` in the app's busy look (spinning icon) and unclickable; restores it after. */
export declare const busyWhile: <T>(btn: HTMLButtonElement | null, work: () => Promise<T>) => Promise<T | undefined>;
/** Disables (or enables) `el`, its tooltip carrying `reason` as the warning line while disabled. */
export declare const gate: (el: HTMLElement | null | undefined, off: boolean, reason: string) => void;
/** Enter in `field` (or a descendant matching `match`) clicks `buttonFor(target)`, unless it is disabled or hidden. */
export declare const enterPresses: (field: HTMLElement | null, buttonFor: (target: HTMLElement) => HTMLButtonElement | null | undefined, match?: string | null) => void;
