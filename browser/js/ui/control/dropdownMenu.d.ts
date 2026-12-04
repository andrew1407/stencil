import type { Point } from '../../core/geometry.js';
/** The 12px box round a caret point Sliding's list pours out of; null for no point. */
export declare const arrowBox: (p: Point | null | undefined) => { left: number; top: number; width: number; height: number } | null;
export declare const menuDustPoint: (trigger: HTMLElement | null | undefined) => Point | null;
/** Points the slide entrance's transform-origin at `point` (the caret the motes fly from). */
export declare const growFrom: (menu: HTMLElement | null, point: Point | null,
                                opts?: { left?: number | null; above?: boolean }) => void;
/** Below the trigger whenever the list fits there; above only when it does not and above has more room. */
export declare const dropdownPosition: (args: {
  anchor: { left: number; top: number; bottom: number };
  box: { width: number; height: number };
  viewport: { width: number; height: number };
  gap?: number; margin?: number;
}) => { left: number; top: number };
export declare const placeMenu: (menu: HTMLElement | null, trigger: HTMLElement | null) => void;
/** What a trigger is placed against: `fn(trigger)`, a copy shown while it is hidden; identity by default. */
export declare const setMenuAnchor: (fn: ((el: HTMLElement) => HTMLElement) | null) => void;
/** `dismiss`: the owner's close, called when a page scroll carries the trigger off (else the list follows it). */
export declare const showMenu: (menu: HTMLElement | null, control: HTMLElement, opts?: { dismiss?: (() => void) | null }) => void;
export declare const hideMenu: (menu: HTMLElement | null) => void;

export interface DragPickMachine {
  /** Past the slop with the button held. */
  readonly active: boolean;
  press(x: number, y: number): void;
  /** The row under the pointer while dragging (the first move past the slop opens the list), else null. */
  move(x: number, y: number): Element | null;
  /** True when the release ended a drag: it picked the row under it, or closed the list off it. */
  release(x: number, y: number): boolean;
  abort(): void;
}

export declare const createDragPick: (deps: {
  open(): void;
  close(): void;
  isOpen(): boolean;
  rowAt(x: number, y: number): Element | null;
  inList(x: number, y: number): boolean;
  pick(row: Element): void;
  slop?: number;
}) => DragPickMachine;

/** The class the row under a press-drag wears, the latched hover the menus already style. */
export declare const DRAG_PICK_ROW_CLASS: string;

/** Press on `trigger`, drag and release on one of `menu`'s `rows` to pick it (its own click). */
export declare const wireDragPick: (trigger: HTMLElement, menu: HTMLElement, deps: {
  open(): void;
  close(): void;
  isOpen?(): boolean;
  enabled?(): boolean;
  rows?: string;
}) => DragPickMachine | null;
