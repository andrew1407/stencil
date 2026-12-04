// A cheat code's look made the user's own stored settings, given back on an off in the same session.
import type { DrawingApp } from '../../core/drawingApp.js';
import type { MotionPrefs } from '../motion/motionPrefs.js';

export interface SkinLookSettings {
  motion: Partial<MotionPrefs>;
  /** The accent preset key the cheat code sets. */
  accent: string;
  /** The face the cheat code switches to (retrowave: dark); none keeps the user's. */
  theme?: 'light' | 'dark';
}
/** The give-back an off runs; `landingMode` is the motion mode it will leave, read before it runs. */
export interface SkinGiveBack { (): void; landingMode(): string }
/** Stores the skin's motion, accent and face; returns the give-back an off runs. */
export declare const adoptLook: (app: DrawingApp, look: SkinLookSettings) => SkinGiveBack;
