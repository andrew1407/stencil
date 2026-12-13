import type { CropRect } from '../../core/geometry.js';

/** The crop's own state, in ORIGINAL-image pixels; `scale` is the only screen-space number. */
export interface CropState {
  rect: CropRect;
  landscape: boolean;
  aspect: number;
  scale: number;
  iw: number;
  ih: number;
}

export declare const freshCropState: () => CropState;

/** A rect worth opening with — smaller means "no crop fitted yet", not a 0×0 crop. */
export declare const hasCropRect: (state: CropState) => boolean;

export interface CropOverlay {
  /** Settle any flight, show the box and shade, repaint the rect and the read-out. */
  render(): void;
  hide(): void;
  /** The Landscape/Portrait press; `fly` eases the box from its old shape to the new one. */
  recenter(fly?: boolean): void;
  /** A fresh centred rect at the page's aspect; false when no picture is measured yet. */
  fitToPage(): boolean;
  /** Re-read the media's on-screen width into `state.scale`. */
  computeScale(): void;
  settle(): void;
  /** A live drag restarts from the current rect at this client point (after a wheel scale). */
  reanchor(clientX: number, clientY: number): void;
  /** Writes the toggle's Landscape/Portrait face, only when it changed. */
  renderFace(): void;
}

/** The orientation toggle's Landscape and Portrait faces (icon + word). */
export declare const cropOrientFaces: () => string[];

export declare const createCropOverlay: (args: {
  state: CropState;
  els: { box: HTMLElement; shade: HTMLElement; dims: HTMLElement; orient: HTMLElement };
  pageDims: () => { width: number; height: number };
  media: () => HTMLElement;
  onDrag?: () => void;
  /** Replaces the plain `W × H px · orientation` read-out. */
  renderDims?: (() => void) | null;
  /** False: the caller fixes the toggle's width (default true pins it to the wider face). */
  pinFaces?: boolean;
}) => CropOverlay;
