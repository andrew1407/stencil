import type { DrawingApp } from '../../../core/drawingApp.js';
import type { SwatchHover } from '../colorDragSwatches.js';

/** The selected-line bar's swatch ids and the line property each sets. */
export declare const SELECTION_SWATCHES: Readonly<Record<string, 'color' | 'pointColor' | 'fillColor'>>;
/** The hover preview of a colour field whose colour changes the picture, else null. */
export declare const fieldPreview: (app: DrawingApp | null, field: HTMLInputElement, color: string) => Required<SwatchHover> | null;
