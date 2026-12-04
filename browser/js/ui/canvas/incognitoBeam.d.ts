// Neon's incognito frame revealed and erased by a laser beam running the canvas viewport's frame.
type Rect = { x: number; y: number; w: number; h: number };
/** The skin's frame: an outline on the viewport (style, width, colour, offset, how far it reaches out) or the .ig-edge parts. */
export type FrameLook = { box: 'viewport' | 'frame'; color: string; width: number; inset: number;
                          style?: string; offset?: number; grow?: number };
/** The frame's lit share [from, to] of its perimeter at `t`: a show grows from the start, a hide erases from it. */
export declare const beamSpan: (on: boolean, t: number) => [number, number];
/** The strips of a `w × h` box lit over the perimeter span [a, b] px, each `band` deep. */
export declare const spanRects: (w: number, h: number, a: number, b: number, band?: number) => Rect[];
/** The frame the skin draws round the viewport `vp`, read while it shows. */
export declare const frameLook: (vp: Element, cs?: (el: Element) => CSSStyleDeclaration) => FrameLook;
/** The viewport's outline twinned beside it in its section, on a box `look.grow` px larger all round. */
export declare const outlineTwin: (doc: Document, vp: Element, look: FrameLook) => HTMLElement;
/** The beam's trail and head at the lit span's moving end over the `w × h` box at `origin`. */
export declare function paintBeam(ctx: CanvasRenderingContext2D, origin: { x: number; y: number }, w: number, h: number,
                                  look: FrameLook, rgb: [number, number, number], on: boolean, t: number): void;
/** Notes the incognito state; a change under Neon plays the beam. True when one plays. */
export declare function incognitoBeam(on: boolean, doc?: Document): boolean;
