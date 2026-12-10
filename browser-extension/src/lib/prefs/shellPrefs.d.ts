// Classic script (see accent.js): no ES exports — publishes window.StencilTheme / window.StencilMotion / window.StencilSkin.

export interface StencilTheme {
  modes: string[];
  storageKey: string;
  get(): string;
  resolved(): string;
  set(mode: string, from?: string | Element): string;
  onChange(fn: (mode: string) => void): void;
}

export interface StencilMotion {
  modes: string[];
  labels: Array<[string, string]>;
  storageKey: string;
  get(): string;
  set(mode: string): string;
  /** The user's own choice, under the webcore skin's stillness. */
  stored(): string;
  reduced(): boolean;
  particles(): boolean;
  style(): string | null;
  styleFrame(style: number, p: unknown, away: boolean, w: number, len: number, tMs: number): unknown;
  edgeJitter(style: number, k: number, points?: number): number;
  edgePolygon(x: number, y: number, w: number, h: number, grow: number, style?: number): string;
  grainShape(shape: string, x: number, y: number, r: number, a: number): unknown;
  shapePolygon(shape: string, x: number, y: number, r: number, a: number): unknown;
  tintOf(style: number): unknown;
  stopOfTint(tint: unknown, k: number): unknown;
  paletteCss(): string[];
  onChange(fn: (mode: string) => void): void;
}

/** The skins: the one on is stored; turning one on stores its motion, accent and face as the user's. */
export interface StencilSkin {
  storageKey: string;
  /** True while the webcore skin is on. */
  get(): boolean;
  set(on: boolean): boolean;
  /** The skin stamped now: 'webcore', 'aqua', 'retrowave', 'vice', 'destiny', 'creed', 'playstencil', 'feelstencil' or ''. */
  name(): string;
  /** The aqua skin's switch; turning one skin on turns any other off. */
  aqua: { get(): boolean; set(on: boolean): boolean };
  /** The retrowave skin's switch; its look also turns the face dark, given back on off. */
  retrowave: { get(): boolean; set(on: boolean): boolean };
  /** The vice skin's switch; its look (Neon, Pink) also turns the face dark, given back on off. */
  vice: { get(): boolean; set(on: boolean): boolean };
  /** The destiny skin's switch; its look (Fire, Crimson) also turns the face dark, given back on off. */
  destiny: { get(): boolean; set(on: boolean): boolean };
  /** The creed skin's switch; its look (Water, Aqua) also turns the face light, given back on off. */
  creed: { get(): boolean; set(on: boolean): boolean };
  /** The playstencil skin's switch; its look (Transition, Blue) also turns the face light, given back on off. */
  playstencil: { get(): boolean; set(on: boolean): boolean };
  /** The feelstencil skin's switch; its look (Transition, Grass) also turns the face light, given back on off. */
  feelstencil: { get(): boolean; set(on: boolean): boolean };
  /** Records the user's own motion pick under the skin on, so a page load keeps it rather than the skin's motion. */
  motionPicked(): void;
}
