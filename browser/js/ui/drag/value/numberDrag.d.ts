import type { DrawingApp } from '../../../core/drawingApp.js';
import type { IconDragHooks } from '../iconDrag.js';
import type { ValueChip } from './session.js';
import type { SizeProp } from './numberTargets.js';
import type { CanvasDropOptions } from '../canvasDrop.js';

type Hooks = Required<Pick<IconDragHooks, 'start' | 'move' | 'drop' | 'cancel'>>;

export declare const numberCanvasDrop: (app: DrawingApp, prop: SizeProp, n: number) => CanvasDropOptions;
export declare const numberDragHooks: (app: DrawingApp, el: Element, seams?: {
  chipFor?(n: number): ValueChip;
  doc?: Document;
}) => Hooks;
/** One capture listener on `root`: a number's first press wires it as a drag source. */
export declare const wireNumberDrag: (app: DrawingApp, root?: Document | HTMLElement) => void;
