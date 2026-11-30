// Classic script (see accent.js): no ES exports — extends window.StencilKit with Neon's palette swap.

export interface NeonSwapKit {
  /** The swap's length (ms): a Neon window's opening, as the browser's NEON_SWAP_MS. */
  NEON_SWAP_MS: number;
  /** The edge a `w × h` box lights from: 'left', or 'up' when it is taller than wide. */
  neonSide(w: number, h: number): 'left' | 'up';
  /** The @keyframes `name` lighting a box from `side` as far as the seam; '' before the painter loads. */
  neonKeyframes(name: string, side?: 'left' | 'up'): string;
  /** Under Neon, writes the page's reveal onto <html> and answers true; false otherwise, or before the painter loads. */
  writeNeonShape(root: HTMLElement, px: { x: number; y: number; w: number; h: number } | null): boolean;
  /** Mounts the light inside the transition's update, shot from `origin` (the control); `play(ms)` from `ready`. */
  mountNeonSwap(boxes: DOMRect[], origin?: { x: number; y: number } | null): { play(ms: number): void; stop(): void } | null;
}
