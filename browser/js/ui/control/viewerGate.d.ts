// The editor's controls locked while a viewer guest shows its host's project.
import type { DrawingApp } from '../../core/drawingApp.js';
/** Greys or restores the locked controls; `resweep` re-runs every area once the lock lifts. */
export declare const viewerGates: (app: DrawingApp, resweep: () => void, doc?: Document) => void;
