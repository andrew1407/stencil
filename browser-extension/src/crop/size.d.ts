// Shapes for crop/size.js — the crop's W × H as two editable, aspect-locked, clamped fields.
import type { CropState } from './handoff.js';

export interface CropSize {
  /** Writes state.crop's size, the fields' max and the orientation word back. */
  render(): void;
}

/** `onSized` redraws after a typed size has been stored in state.crop. */
export declare function createCropSize(
  opts: { state: CropState; aspect: () => number; onSized: () => void },
): CropSize;
