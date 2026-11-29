// The core's page-fit ops over the wasm ABI: the page under a PAGE_FIT mode and the
// pixel→page affine map (core/page/pageMetrics pageMapping; JS twin core/parse/pageFit.js).
import { heapAlloc } from './coreMarshal.js';

export const buildPageFitOps = (core, { F64 }) => {
  const cFitDims = core.cwrap('stencil_pageFitDimensions', null, ['string', 'number', 'number', 'number', 'number', 'string', 'number', 'number']);
  const cMapping = core.cwrap('stencil_pageMapping', null, ['number', 'number', 'number', 'number', 'string', 'string', 'number']);
  return {
    pageFitDimensions(name, cw, ch, customW, customH, fit) {
      const out = heapAlloc(core, 2 * F64);
      try {
        cFitDims(name, cw, ch, customW, customH, String(fit ?? ''), out, out + F64);
        return { width: core.getValue(out, 'double'), height: core.getValue(out + F64, 'double') };
      } finally {
        core._free(out);
      }
    },

    pageMapping(dims, cw, ch, fit, anchor) {
      const out = heapAlloc(core, 4 * F64);
      try {
        cMapping(dims.width, dims.height, cw, ch, String(fit ?? ''), String(anchor ?? ''), out);
        const at = (i) => core.getValue(out + i * F64, 'double');
        return { sx: at(0), sy: at(1), ox: at(2), oy: at(3) };
      } finally {
        core._free(out);
      }
    },
  };
};
