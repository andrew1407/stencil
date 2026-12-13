// Where the canvas tooltip's box stands for a pointer: beside and below a cursor, centred above a fingertip.
export declare const SCREEN_EDGE_PX: number;
/** The pointer a placement answers; an unknown one is placed as a cursor. */
export declare const TIP_POINTER: Readonly<{ CURSOR: 'cursor'; FINGER: 'finger' }>;
export type TipPointer = typeof TIP_POINTER[keyof typeof TIP_POINTER];
/** The box's top-left in client px for a `pointer` at (x, y). */
export declare const placeTip: (box: { width: number; height: number }, x: number, y: number,
  view: { width: number; height: number }, pointer?: TipPointer) => { left: number; top: number };
