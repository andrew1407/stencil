// A touch tap on a point or a line outside drawing waits out the double-tap window before it selects: a second tap
// there shows the hover tooltip instead and selects nothing. Every other tap clicks at once.
import type { DrawingApp } from '../drawingApp.js';
import type { TouchSession } from './drag.js';

/** A stationary tap: a click, held back on a shape for a possible second tap that shows its tooltip. */
export declare const tapAt: (app: DrawingApp, e: TouchEvent, st: TouchSession) => void;
/** Forgets a held-back tap without running it. */
export declare const dropWaitingTap: () => void;
