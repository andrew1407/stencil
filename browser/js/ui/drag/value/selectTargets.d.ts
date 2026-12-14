import type { DrawingApp } from '../../../core/drawingApp.js';
import type { IconDragHooks } from '../iconDrag.js';
import type { ValueTarget } from './session.js';

export type SelectKind = 'style' | 'imageFilter' | 'compareMode';
/** One selector value in flight: its kind and value, the lifted face (never lit), the row's own select and pick. */
export interface SelectDrag {
  kind: SelectKind;
  v: string;
  source?: Element | null;
  own?: HTMLSelectElement | null;
  pick?: (() => void) | null;
}
type Hooks = Required<Pick<IconDragHooks, 'start' | 'move' | 'drop' | 'cancel'>>;

/** Each value selector's id and the kind of value it holds. */
export declare const SELECT_KINDS: Readonly<Record<string, SelectKind>>;
export declare const selectKindOf: (sel: Element | null | undefined) => SelectKind | null;
/** An enhanced select's trigger, else the select itself. */
export declare const selectFace: (sel: HTMLSelectElement | null | undefined) => Element | null;
export declare const optionLabel: (sel: HTMLSelectElement | null | undefined, value: string) => string;
/** Every selector of the drag's kind that can take it, each a value-drag target. */
export declare const selectTargets: (app: DrawingApp, drag: SelectDrag, doc?: Document) => ValueTarget[];
/** The canvas as the drag's target: lit while a line can take the style, or a selector the value. */
export declare const selectCanvasDrop: (app: DrawingApp, drag: SelectDrag, doc?: Document) => Hooks;
