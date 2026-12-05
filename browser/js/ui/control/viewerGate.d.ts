// The editor's controls locked while a viewer guest shows its host's project.
import type { DrawingApp } from '../../core/drawingApp.js';
/** Greys or restores the locked controls; `resweep` re-runs every area once the lock lifts, `setOff` writes a
 *  control's state (the sweep's view-model) in place of its `disabled`. */
export declare const viewerGates: (app: DrawingApp, resweep: () => void, doc?: Document,
  setOff?: ((id: string, off: boolean) => void) | null) => void;
