// The directory a relative path in a Bash command is written from, starting where the shell stands (the payload's cwd,
// else the repo root). cwdAt follows only a `cd DIR && …` chain it is sure ran; cwdsAt lists every directory the write
// may run in (each cd before it run or not, in a group too), so a write is judged from all of them.

import path from 'node:path';
import { resolveAbs } from '../paths.mjs';
import { shellMask } from './mask.mjs';
import { expandVars, varsAt } from './vars.mjs';

// The shell's list operators, kept by the split; `&` only where it is not part of `>&` / `&>` / `|&`.
export const OPS = /(&&|\|\||;|\n|\|(?!\|)|(?<![<>&|])&(?![>&]))/;
const GROUPING = /[(){}]|\$\(|`/;
const CD = /^\s*cd\s+(\S+)\s*$/;
// A cd target the guard can name: no variable but a leading $HOME, no glob or quote, not `-`.
const plain = (d) => d !== '-' && !d.startsWith('-') && !/[*?[\]`'"]/.test(d.replace(/^(\$HOME|\$\{HOME\})/, '')) &&
  !d.replace(/^(\$HOME|\$\{HOME\})/, '').includes('$');

const startOf = (ctx) => ctx.startDir || ctx.repoRoot;

// The absolute directory the text at `index` of `cmd` runs in.
export function cwdAt(cmd, index, ctx) {
  const base = startOf(ctx);
  const before = shellMask(cmd).slice(0, index);
  if (GROUPING.test(before)) return base;
  const parts = before.split(OPS);   // [segment, op, segment, op, …, the write's own segment]
  // Back over `&&` and pipes: a pipeline after `cd DIR &&` runs in DIR too, though a cd inside one moves only itself.
  let start = parts.length - 1;
  while (start >= 2 && (parts[start - 1] === '&&' || parts[start - 1] === '|')) start -= 2;
  const chain = [];
  for (let i = start; i < parts.length - 1; i += 2) {
    if (!/^\s*cd(\s|$)/.test(parts[i])) continue;
    const m = parts[i].match(CD);
    if (!m || parts[i - 1] === '|' || parts[i + 1] === '|') return base;   // unreadable, or in a pipeline
    chain.push(m[1]);
  }
  if (!chain.length) return base;
  if (!chain.every(plain)) return base;
  // An earlier cd outside the chain may or may not have run: a relative first step is then from somewhere unknown.
  const earlier = parts.slice(0, start).some((p, i) => i % 2 === 0 && /^\s*cd(\s|$)/.test(p));
  if (earlier && !isAbsoluteish(chain[0])) return base;
  return chain.reduce((dir, d) => resolveAbs(d, { ...ctx, repoRoot: dir }), base);
}

const MAX_PLACES = 16;
// A place the guard could not name: a relative path written from it may land anywhere.
export const UNKNOWN = null;
const CD_TARGET = /^\s*cd(?:\s+--)?(?:\s+(?:"([^"]*)"|'([^']*)'|(\S+)))?\s*$/;
// Inside a group or a substitution every statement boundary counts, and no cd is sure to have run.
const LOOSE = /(&&|\|\||[;|\n&(){}`]|\$\()/;

// Every directory the text at `index` may run in: a cd joined to it by `&&` and pipes alone always moves it, any other
// may not. A quoted target and a variable the command set itself are read; a cd that still cannot be named adds UNKNOWN.
export function cwdsAt(cmd, index, ctx) {
  const text = String(cmd);
  const before = shellMask(text).slice(0, index);
  const grouped = GROUPING.test(before);
  const parts = before.split(grouped ? LOOSE : OPS);
  let places = [startOf(ctx)];
  let unknown = false;
  let at = 0;
  for (let i = 0; i < parts.length - 1; i += 2) {
    const from = at;
    at += parts[i].length + parts[i + 1].length;
    if (!/^\s*cd(\s|$)/.test(parts[i])) continue;
    if (parts[i - 1] === '|' || parts[i + 1] === '|') continue;   // a pipeline's cd moves only its own subshell
    const m = CD_TARGET.exec(text.slice(from, from + parts[i].length));
    const target = m && expandVars(m[1] ?? m[2] ?? m[3] ?? '~', varsAt(text, from), ctx.env);
    if (!target || !plain(target)) { unknown = true; continue; }
    const moved = places.map((dir) => resolveAbs(target, { ...ctx, repoRoot: dir }));
    const always = !grouped && parts.slice(i + 1).every((p, k) => k % 2 === 1 || p === '&&' || p === '|');
    places = [...new Set(always ? moved : [...places, ...moved])];
    if (places.length > MAX_PLACES) { unknown = true; break; }
  }
  return unknown ? [...places.slice(0, MAX_PLACES), UNKNOWN] : places;
}

export const isAbsoluteish = (d) => path.isAbsolute(d) || /^(~|\$HOME|\$\{HOME\})(\/|$)/.test(d);
