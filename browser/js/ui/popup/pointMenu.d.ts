export interface PointMenu {
  /** Opens the trigger's list with its top-left corner on `point` (viewport px). */
  openAt(point: { x: number; y: number }): void;
  /** False refuses the open (no picture yet). */
  canOpen(): boolean;
}

/** Registers `trigger`'s list as one a drop can open at a point. */
export declare const setPointMenu: (trigger: HTMLElement | null,
  menu: { openAt: (point: { x: number; y: number }) => void; canOpen?: () => boolean }) => void;

export declare const pointMenuFor: (trigger: HTMLElement) => PointMenu | null;

/** wireIconDrag hooks: `start` refuses while the list cannot open, `drop` opens it at the release point. */
export declare const pointMenuDragHooks: (trigger: HTMLElement, find?: (trigger: HTMLElement) => PointMenu | null) => {
  start: () => boolean;
  drop: (p: { x: number; y: number }) => void;
};
