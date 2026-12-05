// The shell variables a Bash command sets itself, so a write to `$S/out` after `S=/tmp/x` is judged at the path it
// names. Only a top-level `NAME=literal` statement counts; one set from a substitution or in a subshell stays unread.

import { OPS } from './cwd.mjs';
import { shellMask } from './mask.mjs';

const SET = /^\s*(?:export\s+)?([A-Za-z_]\w*)=/;
const LITERAL = /^(?:"([^"$`\\]*)"|'([^']*)'|([^\s"'$`\\(){}<>*?]*))\s*$/;

// name → value for each assignment before `index` of `cmd`; a later non-literal one forgets the name.
export function varsAt(cmd, index) {
  const text = String(cmd);
  const vars = new Map();
  let at = 0, depth = 0, tick = false;
  for (const part of shellMask(text).slice(0, index).split(OPS)) {
    const own = text.slice(at, at + part.length);
    const set = depth === 0 && !tick ? SET.exec(own) : null;
    if (set) {
      const value = LITERAL.exec(own.slice(set[0].length));
      if (value) vars.set(set[1], value[1] ?? value[2] ?? value[3]);
      else vars.delete(set[1]);
    }
    for (const c of part) {
      if (c === '(' || c === '{') depth++;
      else if (c === ')' || c === '}') depth--;
      else if (c === '`') tick = !tick;
    }
    at += part.length;
  }
  return vars;
}

// `env` supplies the inherited variables the guard trusts (TMPDIR), consulted after the command's own.
export const expandVars = (word, vars, env = {}) =>
  String(word).replace(/\$(?:\{(\w+)\}|(\w+))/g, (m, braced, bare) => vars.get(braced || bare) ?? env[braced || bare] ?? m);
