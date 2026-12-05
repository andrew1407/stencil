// The core's page-fit ops over the wasm ABI: the page under a PAGE_FIT mode and the
// pixel→page affine map (core/page/pageMetrics pageMapping; JS twin core/parse/pageFit.js).
import { heapAlloc, withHeapStrings } from './coreMarshal.js';

export const buildPageFitOps = (core, { F64 }) => {
  const cFitDims = core.cwrap('stencil_pageFitDimensions', null, ['number', 'number', 'number', 'number', 'number', 'number', 'number', 'number']);
  const cMapping = core.cwrap('stencil_pageMapping', null, ['number', 'number', 'number', 'number', 'number', 'number', 'number']);
  return {
    pageFitDimensions(name, cw, ch, customW, customH, fit) {
      const out = heapAlloc(core, 2 * F64);
      try {
        withHeapStrings(core, [name, fit], (pn, pf) => cFitDims(pn, cw, ch, customW, customH, pf, out, out + F64));
        return { width: core.getValue(out, 'double'), height: core.getValue(out + F64, 'double') };
      } finally {
        core._free(out);
      }
    },

    pageMapping(dims, cw, ch, fit, anchor) {
      const out = heapAlloc(core, 4 * F64);
      try {
        withHeapStrings(core, [fit, anchor], (pf, pa) => cMapping(dims.width, dims.height, cw, ch, pf, pa, out));
        const at = (i) => core.getValue(out + i * F64, 'double');
        return { sx: at(0), sy: at(1), ox: at(2), oy: at(3) };
      } finally {
        core._free(out);
      }
    },
  };
};
