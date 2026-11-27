// The viewer lock arriving mid-gesture (pair contract §6b).
import type { DrawingApp } from '../../../core/drawingApp.js';

/** On each pairing change that leaves the editor viewer-locked, drops the gesture in flight; returns the unsubscribe. */
export declare const wireViewerOvertake: (app: DrawingApp, target?: EventTarget) => () => void;
