import type { DrawingApp } from '../../core/drawingApp.js';

/** Wires the Visuals & Settings modal's Sync-visuals-across-tabs check to core/settings/tabLook.js. */
export declare const wireLookSyncRow: (root: ParentNode, app: DrawingApp) => { populate(): void; isDefault(): boolean; reset(): void };
