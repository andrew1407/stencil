// The crop sized from a typed width or height, aspect locked, clamped inside the picture.
// Copied whole into the extension (src/lib/image/cropSize.d.ts), so it imports nothing.
export interface SizedCrop { x: number; y: number; width: number; height: number; }
export type CropSide = 'width' | 'height';

/** The biggest box of this aspect inside an imageW × imageH picture. */
export declare const cropSizeLimits: (aspectWoverH: number, imageW: number, imageH: number) => { width: number; height: number };
/** `cur` resized so `side` reads `value` (clamped to [1, the limit]), the other side by the aspect, centre kept inside. */
export declare const sizeCropSide: (cur: SizedCrop, side: CropSide, value: number, aspectWoverH: number,
  imageW: number, imageH: number) => SizedCrop;
