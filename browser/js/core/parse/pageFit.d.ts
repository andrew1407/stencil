// How the image sits on its page: the PAGE_FIT modes and anchors, the orientation each mode
// forces and the pixel→page affine map. Twin of core/page/pageMetrics (pageMapping).
export type PageFit = 'crop' | 'fitPortrait' | 'fitLandscape' | 'placePortrait' | 'placeLandscape';
export type PageAnchor = 'center' | 'bottomLeft' | 'bottomRight' | 'topLeft' | 'topRight'
  | 'bottomCenter' | 'topCenter' | 'leftCenter' | 'rightCenter';
export interface PageMap { sx: number; sy: number; ox: number; oy: number }
export declare const PAGE_FIT_MODES: readonly PageFit[];
export declare const PAGE_ANCHORS: readonly PageAnchor[];
export declare const DEFAULT_PAGE_FIT: PageFit;
export declare const DEFAULT_PAGE_ANCHOR: PageAnchor;
export declare const normalizePageFit: (fit: unknown) => PageFit;
export declare const normalizePageAnchor: (anchor: unknown) => PageAnchor;
export declare const isPlaceFit: (fit: unknown) => boolean;
/** Page cm under a mode: crop orients to the image; the others force their orientation. */
export declare const pageFitDimensions: (name: string, cw: number, ch: number,
  customW: number, customH: number, fit: string) => { width: number; height: number };
/** {0,0,0,0} for an empty canvas. */
export declare const pageMapping: (dims: { width: number; height: number }, cw: number, ch: number,
  fit: string, anchor: string) => PageMap;
/** The JS references behind the two bound ops (wasm-parity compares against them). */
export declare const pageFitDimensionsJs: typeof pageFitDimensions;
export declare const pageMappingJs: typeof pageMapping;
