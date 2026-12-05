// The destiny glyphs' geometry on the 24 grid: polygons wound solid or hole.
export type Pt = [number, number];
export interface Piece { p: Pt[]; hole: boolean }
export interface RunePart { cls?: string; s?: Piece[]; i?: Piece[]; k?: [Pt, Pt][]; kw?: number }
/** Polygons as one path, solids wound positive and holes negative. */
export declare const pathOf: (polys: Piece[]) => string;
/** Cut lines as one path. */
export declare const linesOf: (lines: [Pt, Pt][]) => string;
export declare const poly: (...pts: Pt[]) => Piece[];
/** A blade a→b, `w` wide, its ends tapering over `ta`/`tb` of its length (0 = square). */
export declare const blade: (a: Pt, b: Pt, w: number, ta?: number, tb?: number) => Piece[];
export declare const bar: (a: Pt, b: Pt, w: number) => Piece[];
export declare const diamond: (cx: number, cy: number, rx: number, ry?: number) => Piece[];
export declare const holeDiamond: (cx: number, cy: number, rx: number, ry?: number) => Piece[];
export declare const disc: (cx: number, cy: number, r: number) => Piece[];
export declare const ring: (cx: number, cy: number, r: number, w: number) => Piece[];
/** A crescent band from a0 to a1 degrees, clockwise on screen. */
export declare const arc: (cx: number, cy: number, r: number, w: number, a0: number, a1: number, ta?: number, tb?: number, n?: number) => Piece[];
export declare const arrowHead: (tip: Pt, deg: number, len: number, wid: number, notch?: number) => Piece[];
export declare const arcArrow: (cx: number, cy: number, r: number, w: number, a0: number, a1: number, len?: number, wid?: number) => Piece[];
export declare const vee: (a: Pt, b: Pt, c: Pt, w: number) => Piece[];
export declare const plate: (x: number, y: number, w: number, h: number, c?: number) => Piece[];
export declare const frame: (x: number, y: number, w: number, h: number, t?: number, c?: number) => Piece[];
export declare const page: (x0: number, y0: number, x1: number, y1: number, fold?: number, t?: number) => Piece[];
export declare const stadium: (a: Pt, b: Pt, r: number, w?: number) => Piece[];
export declare const lens: (a: Pt, b: Pt, hw: number, w?: number) => Piece[];
export declare const star: (cx: number, cy: number, r: number, ri: number, n?: number, rot?: number) => Piece[];
export declare const gear: (cx: number, cy: number, r: number, teeth?: number) => Piece[];
/** A part list mirrored across x = 12. */
export declare const mirror: (parts: RunePart[]) => RunePart[];
