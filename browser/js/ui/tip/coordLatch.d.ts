/** Ctrl/⌘ tapped twice pins the cursor-coordinate readout. Desktop twin: app/meta/coordLatch.hpp. */
export interface CoordLatch {
  /** True while the readout is pinned. */
  readonly on: boolean;
  /** A non-repeat press of `key` at `now` ms: 'on' pins, 'off' lets go, null counts a first tap. */
  press(key: string, now: number): 'on' | 'off' | null;
  /** Voids a pending first tap (another key or a click came with it). */
  chord(): void;
  /** Lets go; true when it was pinned. */
  drop(): boolean;
}

/** A latch whose two taps must land within `windowMs` (POPOVER.doubleTapMs by default). */
export declare const createCoordLatch: (windowMs?: number) => CoordLatch;
