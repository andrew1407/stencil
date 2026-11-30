// The directory a relative path in a Bash command is written from: a `cd` the command is sure to have run first moves
// it. Only a top-level `cd DIR && …` chain counts (the `&&` skips the rest if the cd fails); a `;`, `||`, pipe,
// subshell, brace group or substitution before the write, or a `cd` it cannot read, leaves the repo root.

import path from 'node:path';
import { resolveAbs } from '../paths.mjs';
import { shellMask } from './mask.mjs';

// The shell's list operators, kept by the split; `&` only where it is not part of `>&` / `&>` / `|&`.
const OPS = /(&&|\|\||;|\n|\|(?!\|)|(?<![<>&|])&(?![>&]))/;
const GROUPING = /[(){}]|\$\(|`/;
const CD = /^\s*cd\s+(\S+)\s*$/;
// A cd target the guard can name: no variable but a leading $HOME, no glob or quote, not `-`.
const plain = (d) => d !== '-' && !d.startsWith('-') && !/[*?[\]`'"]/.test(d.replace(/^(\$HOME|\$\{HOME\})/, '')) &&
  !d.replace(/^(\$HOME|\$\{HOME\})/, '').includes('$');

// The absolute directory the text at `index` of `cmd` runs in.
export function cwdAt(cmd, index, ctx) {
  const before = shellMask(cmd).slice(0, index);
  if (GROUPING.test(before)) return ctx.repoRoot;
  const parts = before.split(OPS);   // [segment, op, segment, op, …, the write's own segment]
  // Back over `&&` and pipes: a pipeline after `cd DIR &&` runs in DIR too, though a cd inside one moves only itself.
  let start = parts.length - 1;
  while (start >= 2 && (parts[start - 1] === '&&' || parts[start - 1] === '|')) start -= 2;
  const chain = [];
  for (let i = start; i < parts.length - 1; i += 2) {
    if (!/^\s*cd(\s|$)/.test(parts[i])) continue;
    const m = parts[i].match(CD);
    if (!m || parts[i - 1] === '|' || parts[i + 1] === '|') return ctx.repoRoot;   // unreadable, or in a pipeline
    chain.push(m[1]);
  }
  if (!chain.length) return ctx.repoRoot;
  if (!chain.every(plain)) return ctx.repoRoot;
  // An earlier cd outside the chain may or may not have run: a relative first step is then from somewhere unknown.
  const earlier = parts.slice(0, start).some((p, i) => i % 2 === 0 && /^\s*cd(\s|$)/.test(p));
  if (earlier && !isAbsoluteish(chain[0])) return ctx.repoRoot;
  return chain.reduce((dir, d) => resolveAbs(d, { ...ctx, repoRoot: dir }), ctx.repoRoot);
}

const isAbsoluteish = (d) => path.isAbsolute(d) || /^(~|\$HOME|\$\{HOME\})(\/|$)/.test(d);

// `target`, written at `index` of `cmd`, as an absolute path.
export const writtenAt = (target, cmd, index, ctx) => resolveAbs(target, { ...ctx, repoRoot: cwdAt(cmd, index, ctx) });
