import type { ViewAnchor, ZoomPan } from '../../../core/zoom/pan.js';

/** The fit drag's step over − or +, added to the scale each repeat. */
export declare const HOLD_STEP: number;
/** ms between the fit drag's steps. */
export declare const HOLD_REPEAT_MS: number;
/** A press's click factor and held rate per second. */
export interface PressKind { readonly factor: number; readonly rate: number; }
/** The − / + buttons' and the zoom keys' press; BIG is the Shift zoom keys'. */
export declare const PRESS: PressKind;
export declare const PRESS_BIG: PressKind;
/** ms: a press of `kind` released sooner is a click. */
export declare const clickMs: (kind?: PressKind) => number;
/** ms: a plain press released sooner is a click. */
export declare const CLICK_MS: number;
/** ms the rest of a click glides in. */
export declare const LAND_MS: number;

/** One continuous step about the viewport centre; `sign` +1 zooms in, −1 out. */
export declare function holdStep(zp: ZoomPan, sign: number): void;
/** The zoom `ms` into a press from `z0`, at the held rate. */
export declare const heldZoom: (z0: number, sign: number, ms: number, kind?: PressKind) => number;
/** Where a click from `z0` lands. */
export declare const clickZoom: (z0: number, sign: number, kind?: PressKind) => number;

export interface HoldZoomClock {
  now(): number;
  frame(fn: () => void): unknown;
  cancelFrame(id: unknown): void;
}

export interface HoldZoom {
  /** Ends the press and any click glide where the zoom stands. */
  stop(): void;
  /** The view the live press zoomed from while it is still a click; null otherwise (a long hold, after stop). */
  pressAnchor(): ViewAnchor | null;
}

export interface ZoomPress extends HoldZoom {
  /** Starts a press toward `sign` (+1 in, −1 out); a press during a click's glide starts where it lands. */
  press(sign: number, kind?: PressKind): void;
  /** Ends the press: a short one glides on to one click step. */
  release(): void;
  /** A press released at once: one click step. */
  tap(sign: number, kind?: PressKind): void;
  pressed(): boolean;
}

/** A zoom press, from a button or a key. */
export declare function createZoomPress(zp: ZoomPan, clock?: HoldZoomClock): ZoomPress;

/** Held = continuous zoom from the press on, stopping on the release; a short press = one click step. */
export declare function setupHoldZoom(zp: ZoomPan, btn: HTMLElement, sign: number, clock?: HoldZoomClock): HoldZoom;
