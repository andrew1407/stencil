// The selected-line bar's entrance and exit in the motion mode.
/** Where the bar's cloud gathers to (`closing` false) or scatters from (true). */
export type BarPoint = (closing: boolean) => { x: number; y: number };
/** Shows the bar; on the hidden -> visible edge it forms as the motion mode says. */
export declare const barIn: (panel: HTMLElement, point: BarPoint) => void;
/** Hides the bar, after its Sliding / Transition flight when one plays. */
export declare const barOut: (panel: HTMLElement, point: BarPoint) => Animation | null;
/** Transition's grow about the bar's transform-origin; false in any other mode. */
export declare const barGrow: (panel: HTMLElement) => boolean;
/** Transition's quicker shrink; null in any other mode. */
export declare const barShrink: (panel: HTMLElement) => Animation | null;
