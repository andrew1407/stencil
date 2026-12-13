// Heap marshalling for the wasm core's raw exports, built once per loaded module: the
// core*Ops modules take it so each op only names its own cwrap signatures.
import type { XY } from './stencilCore.js';
import type { CropRect } from '../geometry.js';

/** A malloc'd flat f64 point buffer; `view` aliases it until memory growth detaches it. */
export interface PointBuffer {
  ptr: number;
  n: number;
  view: Float64Array;
}

export interface CoreMarshal {
  /** sizeof a double, an int64 and an int32 in the core's heap. */
  readonly F64: number;
  readonly I64: number;
  readonly I32: number;
  /** Fills the one kept out slot; `at(i)` reads its i-th double through a fresh HEAPF64 view. */
  withF64Out(fill: (out: number) => void): (i: number) => number;
  /** Runs `fill` against the out slot and reads its first four doubles back as a rect. */
  withRectOut(fill: (out: number) => void): CropRect;
  allocPoints(points: readonly XY[]): PointBuffer;
  /** The string crosses on the HEAP, not cwrap's ~64KB stack. */
  withCString<T>(str: string | null | undefined, fn: (ptr: number, byteLength: number) => T): T;
  /** The one image-sized buffer, grown on demand; the pointer is reused every call. A failed grow
   * throws a CoreHeapError and caches nothing. */
  pixelScratch(bytes: number): number;
  /** Frees that buffer; the next pixel op allocates it again. */
  releasePixelScratch(): void;
}

/** The core's heap could not grow: `_malloc` answered 0. */
export declare class CoreHeapError extends Error {
  constructor(bytes: number);
}
/** `_malloc(bytes)`, or a CoreHeapError instead of a null pointer. */
export declare const heapAlloc: (core: { _malloc(bytes: number): number }, bytes: number) => number;
/** One buffer per size; a failure frees those already taken, then throws. */
export declare const heapAllocAll: (core: { _malloc(bytes: number): number; _free(ptr: number): void },
  sizes: readonly number[]) => number[];
/** A CoreHeapError, or a WebAssembly.RuntimeError from an abort or a trap. */
export declare const isCoreFault: (err: unknown) => boolean;
/** Each op wrapped so a core fault calls `onFault` before it propagates. */
export declare const guardHeapOps: <T extends Record<string, (...args: never[]) => unknown>>(ops: T,
  onFault: (err: Error) => void) => T;
/** A string handed to the core holds a NUL: the call is refused on the wasm and the JS path alike. */
export declare class CoreNulError extends RangeError {
  constructor();
}
/** The op `getFn()` returns, else `jsRef`; a core fault from the op is answered by `jsRef`; a NUL in a string argument throws CoreNulError. */
export declare const withJsFallback: <F extends (...args: never[]) => unknown>(getFn: () => F | null | undefined, jsRef: F) => F;
/** NUL-terminated heap copies of `strs` for one call, freed after `fn(...ptrs)`; a string holding a NUL throws CoreNulError. */
export declare const withHeapStrings: <T>(core: unknown, strs: readonly unknown[], fn: (...ptrs: number[]) => T) => T;
export declare const createMarshal: (core: unknown) => CoreMarshal;
