// Function lengths for the 80-line function cap (caps.mjs): every outermost function body of a
// source file — a nested lambda or local function counts toward the one it sits in — found by one
// brace walk over the comment- and string-masked source, with a per-language test of the header
// the brace closes; Python by the indentation its `def` opens.
import path from 'node:path';
import { langOf, mask } from '../moveCheck.mjs';
import { scanPy } from '../commentOnlyDiff.mjs';

export const MAX_FUNCTION_LINES = 80;

const CONTROL = /^(?:if|for|while|switch|catch|else|do|try|finally|with|unsafe|loop|match|defer|errdefer|comptime|select|lock|using|fixed|checked|unchecked|foreach)\b/;
// What a header must look like, per language, to open a function body rather than a block, class or literal.
const HEADER = {
  js: [/\bfunction\b[^{]*$/, /=>\s*$/, /^(?:(?:static|async|get|set)\s+)*\*?\s*[#\w$]+\s*\([^()]*(?:\([^()]*\)[^()]*)*\)\s*$/],
  cpp: [/\)\s*(?:const|noexcept(?:\([^)]*\))?|override|final|mutable|volatile|&{1,2}|->\s*[^;{}]+?|\s)*$/],
  cs: [/\)\s*(?:where\s[^{]*)?$/, /=>\s*$/],
  go: [/^func\b[^{]*$/],
  rs: [/\bfn\b[^{]*$/],
  zig: [/\bfn\b[^{]*$/],
};
const NAME = /([A-Za-z_$#~][\w$]*(?:::[~\w$]+)*)\s*(?:<[^()]*>)?\s*\(/g;

// The text a `{` at `at` closes the header of: back to the last `;`, `{` or `}` at this depth.
const headerBefore = (m, at) => {
  let j = at - 1, depth = 0;
  for (; j >= 0; j--) {
    const c = m[j];
    if (c === ')' || c === ']') depth++;
    else if (c === '(' || c === '[') depth--;
    else if (depth <= 0 && (c === ';' || c === '{' || c === '}')) break;
  }
  return { text: m.slice(j + 1, at), start: j + 1 };
};

const nameOf = (header, lang) => {
  const bind = /(?:const|let|var)\s+([\w$]+)\s*=|([#\w$]+)\s*[:=]\s*(?:async\s*)?(?:function\b|\()/.exec(header);
  if (lang === 'js' && bind && /=>\s*$|function/.test(header)) return bind[1] || bind[2];
  let last = null;
  for (const m of header.matchAll(NAME)) if (!CONTROL.test(m[1])) last = m[1];
  return last || '(anonymous)';
};

const lineAt = (src, i) => {
  let n = 1;
  for (let k = 0; k < i; k++) if (src.charCodeAt(k) === 10) n++;
  return n;
};

const PY_DEF = /^(?:async\s+)?def\s+([A-Za-z_]\w*)/;
const pyMask = (src, spans) => spans.map((s) => {
  const t = src.slice(s.start, s.end);
  return s.kind === 'code' ? t : t.replace(/[^\n]/g, s.kind === 'comment' ? ' ' : 'x');
}).join('');

// An outermost `def` runs to the last non-blank line before the next logical line indented no
// deeper; a line inside brackets, a string or after a `\` continues the one above it.
const pythonFunctions = (src) => {
  const spans = scanPy(src);
  const inLit = new Uint8Array(src.length + 1);
  for (const s of spans) if (s.kind === 'literal') inLit.fill(1, s.start + 1, s.end);
  const out = [];
  let depth = 0, joined = false, pos = 0, last = 0, open = null;
  const close = () => { out.push({ name: open.name, line: open.line, lines: last - open.line + 1 }); open = null; };
  pyMask(src, spans).split('\n').forEach((line, k) => {
    const text = line.trim();
    if (text && !(depth > 0 || joined || inLit[pos])) {
      const indent = line.length - line.trimStart().length;
      if (open && indent <= open.indent) close();
      const def = open ? null : PY_DEF.exec(text);
      if (def) open = { name: def[1], indent, line: k + 1 };
    }
    if (text) last = k + 1;
    for (const c of line) {
      if ('([{'.includes(c)) depth++;
      else if (')]}'.includes(c)) depth = Math.max(0, depth - 1);
    }
    joined = line.trimEnd().endsWith('\\');
    pos += line.length + 1;
  });
  if (open) close();
  return out;
};

// [{ name, line, lines }] for one file; [] for a language the walk does not read.
export const functionsOf = (file, src) => {
  if (path.extname(file).toLowerCase() === '.py') return pythonFunctions(src);
  const lang = langOf(file);
  if (!lang || !HEADER[lang]) return [];
  const m = mask(src, lang);
  const out = [];
  const stack = [];   // { fn, start, name } per open brace
  for (let i = 0; i < m.length; i++) {
    const c = m[i];
    if (c === '{') {
      const outer = stack.some((s) => s.fn);
      const { text, start } = headerBefore(m, i);
      const h = text.replace(/\s+/g, ' ').trim();
      const fn = !outer && h !== '' && !CONTROL.test(h) && HEADER[lang].some((re) => re.test(h));
      const at = start + (text.length - text.trimStart().length);
      stack.push({ fn, start: at, name: fn ? nameOf(h, lang) : '' });
    } else if (c === '}') {
      const top = stack.pop();
      if (top?.fn) {
        const line = lineAt(src, top.start);
        out.push({ name: top.name, line, lines: lineAt(src, i) - line + 1 });
      }
    }
  }
  return out;
};

// `file#name` for each function over the cap, a repeated name numbered in file order (`name~2`).
export const overCap = (file, src, cap = MAX_FUNCTION_LINES) => {
  const seen = new Map();
  const out = [];
  for (const f of functionsOf(file, src)) {
    const k = (seen.get(f.name) || 0) + 1;
    seen.set(f.name, k);
    if (f.lines > cap) out.push({ key: `${file}#${f.name}${k > 1 ? `~${k}` : ''}`, lines: f.lines, line: f.line });
  }
  return out;
};
