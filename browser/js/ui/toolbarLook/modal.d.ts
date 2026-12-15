import type { DrawingApp } from '../../core/drawingApp.js';
import type { StencilElement } from '../base.js';

/** The Top menu look window: edits a copy of the toolbar layout, applied on Save. */
export declare class StencilToolbarLookModal extends StencilElement {
  /** Opens it, growing out of `from`. */
  open(from?: Element | null): void;
  /** Closes it when open, else opens it out of `from` (its hotkey, openToolbarLook). */
  toggle(from?: Element | null): void;
  static inner(): string;
  static template(): string;
  wire(app: DrawingApp): void;
}
