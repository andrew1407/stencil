export interface PopupSize { width: number; height: number }
export interface PopupPos { left: number; top: number }
/** At `point`, flipped left or up past an edge `margin` px in, never nearer the top-left than `margin`. */
export declare const flipAt: (point: { x: number; y: number }, size: PopupSize, view: PopupSize, margin?: number) => PopupPos;
/** Right edge on the anchor's, `gap` px below it, or above when it would cross the window's foot. */
export declare const underAnchor: (anchor: { right: number; bottom: number; top: number }, size: PopupSize, view: PopupSize,
  gap?: number, margin?: number) => PopupPos;
/** At `point`, pushed back inside the window: `min` px off its top-left, `edge` px off its right and foot. */
export declare const clampAt: (point: { x: number; y: number }, size: PopupSize, view: PopupSize, min?: number, edge?: number) => PopupPos;
/** Measures the popup and the window, writes `at(size, view)` as its fixed position; returns the box. */
export declare const placePopup: (el: HTMLElement, at: (size: PopupSize, view: PopupSize) => PopupPos) => PopupPos & PopupSize;
