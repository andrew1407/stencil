// The retrowave picture's scenery painters.
type Ridges = { fill: string; edge: string; wire: string; ridges: [number, number][][] };
/** One set of ridges (the horizon's mountains by default, or the side hills) as neon wireframe. */
export declare const paintRidges: (ctx: CanvasRenderingContext2D, w: number, h: number, set?: Ridges) => void;
/** The small neon palms on the side hills. */
export declare const paintPalms: (ctx: CanvasRenderingContext2D, w: number, h: number) => void;
/** The neon triangle outlines at the picture's edges. */
export declare const paintTriangles: (ctx: CanvasRenderingContext2D, w: number, h: number) => void;
