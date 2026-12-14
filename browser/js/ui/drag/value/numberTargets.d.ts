import type { DrawingApp } from '../../../core/drawingApp.js';
import type { ValueTarget } from './session.js';

export type SizeProp = 'thickness' | 'pointSize';
export interface NumberSource {
  el: HTMLElement;
  prop: SizeProp;
  read(): number;
}

/** The toolbar's number field ids and the size each sets. */
export declare const TOOLBAR_NUMBERS: Readonly<Record<string, SizeProp>>;
/** The selected-line bar's number field ids (docked and fullscreen) and the size each sets. */
export declare const SELECTION_NUMBERS: Readonly<Record<string, SizeProp>>;
export declare const numberSourceOf: (app: DrawingApp, node: Element | null) => NumberSource | null;
export declare const numberTargets: (app: DrawingApp, drag: { source: Element; n: number }, doc?: Document) => ValueTarget[];
