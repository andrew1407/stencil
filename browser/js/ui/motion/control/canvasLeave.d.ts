// The emptied editor's picture leaving in the motion mode, then the canvas settling empty.
/** The viewport class that keeps the emptied editor's card hidden while the picture waits to leave. */
export declare const HOLDING_CLASS: string;
/** Takes the leave at the clear; the returned call plays it then `settle()`s the canvas, or with `after` holds the card
 *  until that settles and plays then, painted back from copies taken now when `keep` (the default). The newest leave
 *  per editor owns the canvas, and a picture landed within the wait plays nothing. */
export declare const takeCanvasLeave: (app: object, hadPicture: boolean, settle: () => void,
  opts?: { after?: PromiseLike<unknown> | null; keep?: boolean }) => () => void;
