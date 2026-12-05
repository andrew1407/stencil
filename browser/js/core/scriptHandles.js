// The wasm side of the .stc engine (core/wasmScriptApi.cpp): parse into an opaque handle,
// read the whole program out, destroy it. Everything the handle returns dies with it, so
// each read is copied into a plain object before scriptDestroy.
import { OP_KINDS, SOURCE_KINDS, TOKEN_KINDS } from './script/types.js';
import { heapAlloc } from './abi/coreMarshal.js';

const I32 = 4;
const nums = (n) => Array.from({ length: n }, () => 'number');
const utf8 = new TextDecoder();

const wrapExports = (core) => ({
  parse: (ptr, len) => core.ccall('stencil_scriptParse', 'number', ['number', 'number'], [ptr, len]),
  destroy: core.cwrap('stencil_scriptDestroy', null, ['number']),
  errorCount: core.cwrap('stencil_scriptErrorCount', 'number', ['number']),
  diagCount: core.cwrap('stencil_scriptDiagCount', 'number', ['number']),
  diagAt: core.cwrap('stencil_scriptDiagAt', 'string', nums(7)),
  diagRelated: core.cwrap('stencil_scriptDiagRelated', 'number', nums(5)),
  tokenCount: core.cwrap('stencil_scriptTokenCount', 'number', ['number']),
  tokens: core.cwrap('stencil_scriptTokens', 'number', nums(3)),
  blockCount: core.cwrap('stencil_scriptBlockCount', 'number', ['number']),
  blockAt: core.cwrap('stencil_scriptBlockAt', 'string', nums(6)),
  opCount: core.cwrap('stencil_scriptOpCount', 'number', ['number']),
  opPack: core.cwrap('stencil_scriptOpPack', 'number', nums(4)),
  dump: core.cwrap('stencil_scriptDump', 'string', ['number']),
});

// UTF8ToString is not in EXPORTED_RUNTIME_METHODS, so read the NUL-terminated bytes
// straight out of the heap. HEAPU8 is re-read per call: memory growth detaches it.
const cstr = (core, ptr) => {
  if (!ptr) return '';
  const heap = core.HEAPU8;
  let end = ptr;
  while (heap[end] !== 0) end += 1;
  return utf8.decode(heap.subarray(ptr, end));
};

const readDiagnostics = ({ core, c, slot, readInt }, h, n) => {
  const list = [];
  for (let i = 0; i < n; i += 1) {
    const msg = c.diagAt(h, i, slot(0), slot(1), slot(2), slot(3), slot(4));
    const d = {
      severity: readInt(0) === 0 ? 'error' : 'warning',
      line: readInt(1),
      col: readInt(2),
      len: readInt(3),
      // The 5th slot holds a char** to the code string, itself handle-owned.
      code: cstr(core, readInt(4)),
      message: msg ?? '',
    };
    if (c.diagRelated(h, i, slot(0), slot(1), slot(2)) === 1) {
      d.related = { line: readInt(0), col: readInt(1), len: readInt(2) };
    }
    list.push(d);
  }
  return list;
};

// One crossing: (kind, line, col, len) per token, read over the heap the call wrote.
const readTokens = ({ core, c }, h, n) => {
  if (n === 0) return [];
  const buf = heapAlloc(core, n * 4 * I32);
  try {
    const got = Math.max(0, c.tokens(h, buf, n));
    const q = new Int32Array(core.HEAPU8.buffer, buf, got * 4);
    const list = new Array(got);
    for (let i = 0; i < got; i += 1) {
      // the span is what an editor paints by; only the fallback fills the lexeme
      list[i] = { kind: TOKEN_KINDS[q[4 * i]] ?? 'ident', line: q[4 * i + 1], col: q[4 * i + 2], len: q[4 * i + 3], text: '' };
    }
    return list;
  } finally {
    core._free(buf);
  }
};

const readBlocks = ({ c, slot, readInt }, h, n) => {
  const list = [];
  for (let i = 0; i < n; i += 1) {
    const source = c.blockAt(h, i, slot(0), slot(1), slot(2), slot(3));
    list.push({ source: source ?? '', kind: SOURCE_KINDS[readInt(0)] ?? 'project', frame: readInt(1),
      opStart: readInt(2), opCount: readInt(3), line: 1 });
  }
  return list;
};

// One op out of scriptOpPack's bytes: 8 header ints, the nums, then each string by its length.
const unpackOp = (core, buf, size) => {
  const view = new DataView(core.HEAPU8.buffer, buf, size);
  const head = (k) => view.getInt32(4 * k, true);
  let at = 32;
  const opNums = Array.from({ length: head(7) }, () => { at += 8; return view.getFloat64(at - 8, true); });
  const text = () => {
    const len = view.getInt32(at, true);
    at += 4 + len;
    return utf8.decode(core.HEAPU8.subarray(buf + at - len, buf + at));
  };
  const strs = Array.from({ length: head(5) }, text);
  const toks = Array.from({ length: head(6) }, text);
  return { kind: OP_KINDS[head(0)] ?? 'crop', block: head(1), editIndex: head(2), line: head(3),
    col: head(4), len: 0, strs, nums: opNums, toks };
};

// One crossing per op through a buffer grown on demand and kept for the call.
const readOps = ({ core, c }, h, n) => {
  const list = [];
  let cap = 0;
  let buf = 0;
  try {
    for (let i = 0; i < n; i += 1) {
      let need = c.opPack(h, i, buf, cap);
      if (need < 0) continue;
      if (need > cap) {
        if (buf) core._free(buf);
        buf = 0;
        cap = Math.max(need, 2 * cap, 256);
        buf = heapAlloc(core, cap);
        need = c.opPack(h, i, buf, cap);
      }
      list.push(unpackOp(core, buf, need));
    }
  } finally {
    if (buf) core._free(buf);
  }
  return list;
};

const readProgram = (ctx, h) => {
  const { c } = ctx;
  const diagnostics = readDiagnostics(ctx, h, Math.max(0, c.diagCount(h)));
  const errorCount = Math.max(0, c.errorCount(h));
  return {
    tokens: readTokens(ctx, h, Math.max(0, c.tokenCount(h))),
    diagnostics,
    blocks: readBlocks(ctx, h, Math.max(0, c.blockCount(h))),
    ops: readOps(ctx, h, Math.max(0, c.opCount(h))),
    errorCount,
    hasErrors: errorCount > 0,
  };
};

export const buildScriptOps = (core, { withCString }) => {
  const c = wrapExports(core);
  // ONE scratch slot for every out-parameter, taken once: a _malloc/_free pair per token churned
  // the heap on every keystroke. The widest call writes 7 ints.
  const out = heapAlloc(core, 7 * I32);
  const ctx = { core, c, slot: (i) => out + i * I32, readInt: (i) => core.getValue(out + i * I32, 'i32') };

  // Parses `src` and hands the live handle to `read`, destroying it after.
  const withHandle = (src, read, empty) => withCString(src, (ptr, len) => {
    const h = c.parse(ptr, len);
    if (!h) return empty;
    try { return read(h); } finally { c.destroy(h); }
  });

  return {
    scriptParse: (text) => {
      const src = String(text ?? '');
      const program = withHandle(src, (h) => readProgram(ctx, h),
        { tokens: [], diagnostics: [], blocks: [], ops: [], errorCount: 0, hasErrors: false });
      // The canonical dump nothing at runtime reads: a test asks, and the text is parsed again for it.
      let dump = null;
      Object.defineProperty(program, 'dump', { get: () => (dump ??= withHandle(src, (h) => c.dump(h) ?? '', '')) });
      return program;
    },
  };
};
