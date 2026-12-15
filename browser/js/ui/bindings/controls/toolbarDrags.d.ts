import type { DrawingApp } from '../../../core/drawingApp.js';
import type { HoldZoom } from '../viewport/holdZoom.js';
import type { Previewer, DragPreview } from '../../../core/app/dragPreview.js';

/** The toolbar element, searched through its scoped `$`. */
export interface ToolbarRoot { $(id: string): HTMLElement | null; }

/** The icons a drop on the canvas fires as their click does. */
export declare const CANVAS_CLICK_IDS: readonly string[];

/** The checks a drop on the canvas toggles: [input id, setting key]; their label is what drags. */
export declare const CANVAS_CHECKS: readonly (readonly [string, string])[];

/** The icons whose drop away opens their list (the double-click one) at the release point. */
export declare const MENU_DROP_IDS: readonly string[];

/** [icon id, what its drop on the canvas does, what hovering the canvas previews], one row per canvas-drop icon. */
export declare function canvasActs(app: DrawingApp, bar: ToolbarRoot): [string, () => unknown, Previewer][];

/** [check id, its label (what drags), its canvas-drop options], one row per CANVAS_CHECKS entry. */
export declare function canvasChecks(app: DrawingApp, bar: ToolbarRoot): [string, HTMLLabelElement | null, {
  act: () => void; preview: DragPreview; enabled: () => boolean;
}][];

/** Wires every draggable toolbar icon under `bar`; the ids that took a drag. */
export declare function wireToolbarDrags(
  app: DrawingApp,
  bar: ToolbarRoot | null,
  holds?: { in?: HoldZoom; out?: HoldZoom },
): string[];

