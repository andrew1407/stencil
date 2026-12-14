import type { HoldZoomClock } from '../viewport/holdZoom.js';

export interface ZoomKeys {
  /** A keydown toward `sign` (+1 in, −1 out), `big` for the Shift step; auto-repeat is ignored, no event taps once. */
  key(e: KeyboardEvent | null | undefined, sign: number, big?: boolean): void;
  /** Alt+= / Alt+− (numpad + / −), Shift for the big press; true when the keydown was one of them. */
  altPlusMinus(e: KeyboardEvent): boolean;
  /** Ends any press and removes the listeners. */
  dispose(): void;
}

/** The zoom keys pressed as the − / + buttons are: tap = one step, hold = continuous until keyup or blur. */
export declare function wireZoomKeys(app: object, clock?: HoldZoomClock): ZoomKeys;
