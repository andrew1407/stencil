// The shared C++ core singleton: owns the wasm build and typed wrappers over its raw
// extern "C" exports. The artifact is generated and may be absent, so init() imports it
// dynamically and degrades to the JS fallbacks; Node never loads wasm.
import type { CropRect } from '../geometry.js';
import type { FormulaContext } from '../parse/formulaContext.js';
import type { HoldDrawOptions, WasmHoldDrawController, WasmHistoryStack } from './coreHandles.js';
import type { LineOps } from './coreLineOps.js';

export interface XY { x: number; y: number; }
export type FilterMode = 'none' | 'bw' | 'sepia' | 'custom' | 'invert' | 'contour';

/** The wasm op map, keyed like the JS reference implementations each one replaces. */
export interface CoreOps extends LineOps {
  parseHex(hex: string): { r: number; g: number; b: number } | null;
  distToSegment(px: number, py: number, a: XY, b: XY): number;
  formulaValidate(expr: string, varName: string): boolean;
  formulaApply(expr: string, varName: string, val: number, allowFormulas: boolean): number;
  formulaValidateCtx(expr: string, ctx: FormulaContext): boolean;
  formulaApplyCtx(expr: string, varName: string, val: number, allowFormulas: boolean,
    ctx: FormulaContext): number;
  /** Each raw page point with f(x) and f(y) applied, both raw axes in reach; '' = identity axis. */
  formulaApplyPoints(exprX: string, exprY: string, raws: readonly XY[], ctx: FormulaContext): XY[];
  /** ms, 0 = keep forever; null when invalid. */
  parseDuration(spec: string | null | undefined): number | null;
  clampScale(scale: number): number;
  /** A zoom step as given up to 100%, multiplied by the scale above it. */
  zoomStepAt(scale: number, step: number): number;
  /** The bounds clampScale clamps into, as scales. */
  zoomMin(): number;
  zoomMax(): number;
  /** A swept rect's fit: the scale (capped at zoomMax) and the centring scroll. */
  rectZoom(x1: number, y1: number, rectW: number, rectH: number, availW: number, availH: number):
    { scale: number; scrollLeft: number; scrollTop: number };
  shouldCloseShape(points: readonly XY[], click: XY, pointSize: number): boolean;
  pageDimensions(name: string, cw: number, ch: number, customW: number, customH: number): { width: number; height: number };
  /** Space-separated canonical page-format names, no "custom". */
  pageFormats(): string;
  pageFitDimensions(name: string, cw: number, ch: number, customW: number, customH: number, fit: string): { width: number; height: number };
  pageMapping(dims: { width: number; height: number }, cw: number, ch: number, fit: string, anchor: string): { sx: number; sy: number; ox: number; oy: number };
  pixelToPageRaw(x: number, y: number, dims: { width: number; height: number }, cw: number, ch: number): XY;
  /** Mutates `points` in place. */
  rotatePoints(points: XY[], cx: number, cy: number, angle: number): void;
  /** Radians: the share of `angle` that keeps every in-bounds point inside w × h. */
  clampRotation(points: readonly XY[], cx: number, cy: number, angle: number, w: number, h: number): number;
  flipPoints(points: XY[], horizontal: boolean, cx: number, cy: number): void;
  boundingBoxCenter(points: readonly XY[]): XY;
  /** Mutates `data` in place; r/g/b tint the custom mode. */
  /** In place; with `inHeap`, the result as a view of the wasm heap instead, valid until the next core call. */
  applyFilterRGBA(mode: FilterMode, data: Uint8ClampedArray | Uint8Array, pixelCount: number, r: number, g: number, b: number, inHeap?: boolean): Uint8ClampedArray | void;
  applyContourRGBA(data: Uint8ClampedArray | Uint8Array, width: number, height: number, inHeap?: boolean): Uint8ClampedArray | void;
  isLandscapeOrientation(w: number, h: number): boolean;
  cropAspect(pageWidth: number, pageHeight: number, landscape: boolean): number;
  centeredCrop(imageW: number, imageH: number, aspectWoverH: number): CropRect;
  resizeCropFromCorner(cur: CropRect, corner: number, cursorX: number, cursorY: number, aspectWoverH: number, imageW: number, imageH: number, minSize?: number): CropRect;
  moveCropClamped(cur: CropRect, dx: number, dy: number, imageW: number, imageH: number): CropRect;
  scaleCropCentered(cur: CropRect, factor: number, aspectWoverH: number, imageW: number, imageH: number): CropRect;
  swapCropOrientation(cur: CropRect, aspectWoverH: number, imageW: number, imageH: number): CropRect;
  cropResizeScale(oldWidth: number, newWidth: number): number;
  cropChange(oldRect: CropRect, newRect: CropRect): { orientationChanged: boolean; scale: number };
  rotateCropRectQuarter(r: CropRect, imageW: number, imageH: number, clockwise: boolean): CropRect;
  snapCropRect(r: CropRect, imageW: number, imageH: number): CropRect;
  rotateEditQuarter(crop: CropRect, quarters: number, originalW: number, originalH: number, clockwise: boolean): { crop: CropRect; quarters: number };
  mirrorEdit(crop: CropRect, quarters: number, originalW: number, originalH: number): { crop: CropRect; quarters: number };
  /** The console logo rows (core/format/logoBanner.hpp): the mark alone, or boxed in its panel. */
  logoBanner(mark: string, compact: boolean, boxed: boolean): string[];
  HoldDrawController: new (opts?: HoldDrawOptions) => WasmHoldDrawController;
  HistoryStack: new () => WasmHistoryStack;
}

export type CoreOpName = keyof CoreOps
  | 'projectPeriodMs' | 'projectAddPeriod' | 'projectShouldPersist' | 'projectIsExpired' | 'projectIsExpiringSoon';

export interface StencilCore {
  /** True once the compiled core is live. */
  readonly ready: boolean;
  /** Idempotent; resolves false (JS fallback stays) when the artifact is missing or stale. */
  init(): Promise<boolean>;
  /** Routes to the wasm op when installed, else `jsRef` — read per call, so a boot-time bind picks up the swap.
   * A call the wasm heap cannot serve is answered by `jsRef`, and the core retires to JS for the session. */
  bind<F extends (...args: never[]) => unknown>(name: CoreOpName, jsRef: F): F;
  /** The installed wasm fn, or null — for asymmetric callers with their own fallback. Its call may throw
   * a CoreHeapError (coreMarshal.js) once; the core has then retired and op() returns null. */
  op<K extends keyof CoreOps>(name: K): CoreOps[K] | null;
  readonly opNames: CoreOpName[];
  /** Frees the pixel ops' scratch, as a closed picture leaves it unused; a no-op on the JS fallback. */
  releasePixelScratch(): void;
}

export declare const core: StencilCore;
