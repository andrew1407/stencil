import type { ApiPart } from './apiPart.js';
export declare const createEditorActions: (deps: { app: unknown }) => ApiPart;
/** Line `n` alone (1 the first, -1 the last) by degrees about picture px `at`, its centre when null; throws for no such line. The degrees applied. */
export declare const rotateLineBy: (app: unknown, n: number, degrees: number, at?: { x: number; y: number } | null) => number;
