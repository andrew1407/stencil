// The page-fit half of the wasm op map: the page under a PAGE_FIT mode and the pixel→page
// affine map. Twin of core/parse/pageFit.js.
import type { CoreOps } from './stencilCore.js';
import type { CoreMarshal } from './coreMarshal.js';

export type PageFitOpName = 'pageFitDimensions' | 'pageMapping';

export declare const buildPageFitOps: (core: unknown, m: CoreMarshal) => Pick<CoreOps, PageFitOpName>;
