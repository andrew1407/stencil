// Heap marshalling for the wasm core's raw exports: flat point buffers, rect out-slots,
// C strings and the one reusable pixel scratch. Shared by the core*Ops modules beside it.
// Thrown when the core's heap cannot grow: a _malloc of 0 would alias the heap's start.
export class CoreHeapError extends Error {
  constructor(bytes) { super(`wasm core heap exhausted (${bytes} bytes)`); this.name = 'CoreHeapError'; }
}

export const heapAlloc = (core, bytes) => {
  const ptr = core._malloc(bytes);
  if (!ptr) throw new CoreHeapError(bytes);
  return ptr;
};

// Several buffers for one call: a failure frees the ones already taken before it throws.
export const heapAllocAll = (core, sizes) => {
  const ptrs = [];
  try { for (const n of sizes) ptrs.push(heapAlloc(core, n)); } catch (err) { ptrs.forEach((p) => core._free(p)); throw err; }
  return ptrs;
};

// A heap that cannot grow, or a module that aborted or trapped (its stack and heap are then suspect).
export const isCoreFault = (err) => err instanceof CoreHeapError
  || (typeof WebAssembly !== 'undefined' && err instanceof WebAssembly.RuntimeError);

// Each op, guarded: a core fault calls `onFault` (the core retires its wasm ops) and still throws.
export const guardHeapOps = (ops, onFault) => Object.fromEntries(Object.entries(ops).map(([name, fn]) => [name,
  (...args) => {
    try { return fn(...args); } catch (err) { if (isCoreFault(err)) onFault(err); throw err; }
  }]));

// A string holding a NUL has no C-string form: the core would read it cut there, where its JS twin
// reads it whole. Such a call is refused on either path, never answered by one of them.
export class CoreNulError extends RangeError {
  constructor() { super('a string handed to the core holds a NUL'); this.name = 'CoreNulError'; }
}
const refuseNul = (args) => {
  for (const a of args) if (typeof a === 'string' && a.includes('\0')) throw new CoreNulError();
};

// The wasm op `getFn()` names, else `jsRef`; a call the core faults on is answered by `jsRef` too.
// A string argument holding a NUL refuses the call (CoreNulError) whichever path would answer it.
export const withJsFallback = (getFn, jsRef) => (...args) => {
  refuseNul(args);
  const fn = getFn();
  if (!fn) return jsRef(...args);
  try { return fn(...args); } catch (err) { if (!isCoreFault(err)) throw err; return jsRef(...args); }
};

// NUL-terminated UTF-8 copies of `strs` on the HEAP, never cwrap's ~64KB stack, freed after
// `fn(...ptrs)`. HEAPU8 is re-read per copy, since ALLOW_MEMORY_GROWTH can detach the old view.
const utf8 = new TextEncoder();
const withHeapBytes = (core, bytes, fn) => {
  const ptrs = heapAllocAll(core, bytes.map((b) => b.length + 1));
  try {
    bytes.forEach((b, i) => {
      core.HEAPU8.set(b, ptrs[i]);
      core.HEAPU8[ptrs[i] + b.length] = 0;
    });
    return fn(...ptrs);
  } finally {
    ptrs.forEach((p) => core._free(p));
  }
};
// A string holding a NUL is refused (CoreNulError) before anything is allocated.
export const withHeapStrings = (core, strs, fn) => {
  const texts = strs.map((s) => String(s ?? ''));
  refuseNul(texts);
  return withHeapBytes(core, texts.map((s) => utf8.encode(s)), fn);
};

export const createMarshal = (core) => {
  const F64 = 8, I64 = 8, I32 = 4;

  // ONE out slot of OUT_DOUBLES for the small answers (a crop rect, a zoom), kept for the core's
  // life: a _malloc/_free per pointer move churned the heap. `at(i)` reads a fresh HEAPF64 view.
  const OUT_DOUBLES = 8;
  let outSlot = 0;
  const withF64Out = fill => {
    outSlot ||= heapAlloc(core, OUT_DOUBLES * F64);
    fill(outSlot);
    const heap = core.HEAPF64, base = outSlot / F64;
    return i => heap[base + i];
  };
  // A CropRect {x,y,width,height} from the slot's first four doubles.
  const withRectOut = fill => {
    const at = withF64Out(fill);
    return { x: at(0), y: at(1), width: at(2), height: at(3) };
  };

  // {x,y}[] → a malloc'd flat f64 buffer. Caller frees.
  const allocPoints = points => {
    const n = points.length;
    const ptr = heapAlloc(core, n * 2 * F64);
    const view = new Float64Array(core.HEAPF64.buffer, ptr, n * 2);
    for (let i = 0; i < n; i++) {
      view[2 * i] = points[i].x;
      view[2 * i + 1] = points[i].y;
    }
    return { ptr, n, view };
  };

  // One heap string, its byte length passed beside the pointer.
  const withCString = (str, fn) => {
    const bytes = utf8.encode(str ?? '');
    return withHeapBytes(core, [bytes], (ptr) => fn(ptr, bytes.length));
  };

  // ONE image-sized scratch buffer, grown on demand: a _malloc/_free per filter call churned
  // the heap on every repaint. HEAPU8 is re-read at each use (memory growth detaches it).
  let scratch = { ptr: 0, bytes: 0 };
  const pixelScratch = (bytes) => {
    if (bytes > scratch.bytes) {
      if (scratch.ptr) core._free(scratch.ptr);
      scratch = { ptr: 0, bytes: 0 };   // a failed grow caches nothing; the next call retries
      scratch = { ptr: heapAlloc(core, bytes), bytes };
    }
    return scratch.ptr;
  };

  // Freed with the picture: the allocator takes it back for other calls (a wasm heap never shrinks).
  const releasePixelScratch = () => {
    if (scratch.ptr) core._free(scratch.ptr);
    scratch = { ptr: 0, bytes: 0 };
  };

  return { F64, I64, I32, withF64Out, withRectOut, allocPoints, withCString, pixelScratch, releasePixelScratch };
};
