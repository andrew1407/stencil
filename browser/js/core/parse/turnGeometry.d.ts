// The image turn, a port of core/geometry/turnGeometry: shown = R(degrees)(source - c) + c + (dx, dy),
// c the cropped picture's centre, degrees clockwise on screen in (-180, 180].
import type { Point } from '../geometry.js';

export interface ImageTurn { degrees: number; dx: number; dy: number; }
type TurnLine = { points: Point[] };

export declare const NO_TURN: Readonly<ImageTurn>;
export declare const isTurned: (t: ImageTurn | null | undefined) => boolean;
export declare const normalizeDegrees: (deg: number) => number;
/** `t` followed by `degrees` about the shown point (px, py) of a w × h picture. */
export declare const turnAbout: (t: ImageTurn, degrees: number, px: number, py: number, w: number, h: number) => ImageTurn;
export declare const turnQuarter: (t: ImageTurn, clockwise: boolean) => ImageTurn;
export declare const turnMirror: (t: ImageTurn) => ImageTurn;
/** The source point the shown point (x, y) samples. */
export declare const turnSource: (t: ImageTurn, x: number, y: number, w: number, h: number) => Point;
/** Turns the lines in place, stopped at the edge; the degrees applied and the composed turn. */
export declare const turnEdit: (lines: TurnLine[], t: ImageTurn, degrees: number, px: number, py: number, w: number, h: number) => { applied: number; turn: ImageTurn };
/** One line's points turned in place about `at` (their bbox centre when null), stopped at the edge; the degrees applied. */
export declare const rotateLineEdit: (points: Point[], degrees: number, at: Point | null | undefined, w: number, h: number) => number;
