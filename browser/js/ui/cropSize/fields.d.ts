// The crop's W × H read-out as two editable, aspect-locked, clamped fields. Extension port:
// src/lib/image/cropSizeFields.d.ts.
import type { SizedCrop } from '../../core/parse/cropSize.js';

export interface CropSizeView { rect: SizedCrop; aspect: number; iw: number; ih: number; }

/** Wires the two fields; `render()` writes the rect's size and the fields' max back. */
export declare function wireCropSizeFields(args: {
  width: HTMLInputElement;
  height: HTMLInputElement;
  read: () => CropSizeView;
  apply: (rect: SizedCrop) => void;
}): { render: () => void; dispose: () => void };
