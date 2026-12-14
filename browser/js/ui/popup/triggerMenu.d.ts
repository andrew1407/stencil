/** A toolbar icon's dropdown list, its outside-press and Escape closers and its popover gestures. */
export declare const wireTriggerMenu: (trigger: HTMLElement, opts: {
  /** False refuses the open (no picture yet). */
  canOpen?: () => boolean;
  /** Refills the list on every open; without it the rows are built once and an open list is left alone. */
  build?: ((menu: HTMLUListElement) => void) | null;
  /** Runs after the list hides. */
  onClose?: (() => void) | null;
  /** The trigger's plain click. */
  openFull: (api: { menu: HTMLUListElement; openPopover: () => void; close: () => void }) => void;
  scrollbar?: boolean;
  eagerClick?: boolean;
}) => {
  menu: HTMLUListElement;
  close: () => void;
  /** Opens the same list with its top-left corner on `point` (viewport px), grown out of it. */
  openAt: (point: { x: number; y: number }) => void;
};
