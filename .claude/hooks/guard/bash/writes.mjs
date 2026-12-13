// Where a Bash command writes: the targets of its redirects and of cp / mv / install / ln / tee / dd, and the
// absolute paths those may land on.

import { holdsGuard, isGuardPath, isOutsideRepo, isTmp, resolveAbs } from '../paths.mjs';
import { UNKNOWN, cwdsAt, isAbsoluteish } from './cwd.mjs';
import { shellMask } from './mask.mjs';
import { expandVars, varsAt } from './vars.mjs';

// The path of every `>` / `>>` outside quotes, read off the original command (a quoted target keeps its text).
export const redirectTargets = (cmd) => redirectWrites(cmd).map((w) => w.target);
export function redirectWrites(cmd) {
  const c = String(cmd);
  const out = [];
  for (const m of shellMask(c).matchAll(/>>?/g)) {
    // `>|` forces the write and `>& FILE` sends both streams; `>&2` names a descriptor, not a file.
    const t = c.slice(m.index + m[0].length).match(/^(?:\||&(?=\s*[^\s\d-]))?\s*(["']?)([^\s"'|;&<>]+)\1/);
    if (t) out.push({ target: t[2], index: m.index });
  }
  return out;
}

// Every absolute path `word`, written at `index` of `cmd`, may name: one per directory a `cd` before it may have moved
// to (cwd.mjs). UNKNOWN stands for a relative path written from a directory the guard could not name.
export function landings(word, cmd, index, ctx) {
  const target = expandVars(word, varsAt(cmd, index), ctx.env);
  if (/^\/dev\/(null|stdout|stderr|tty)$/.test(target)) return [];
  return cwdsAt(cmd, index, ctx).map((dir) =>
    (dir === UNKNOWN ? (isAbsoluteish(target) ? resolveAbs(target, ctx) : UNKNOWN) : resolveAbs(target, { ...ctx, repoRoot: dir })));
}

export const writesOutside = (word, cmd, index, ctx) =>
  landings(word, cmd, index, ctx).some((abs) => abs === UNKNOWN || (isOutsideRepo(abs, ctx) && !isTmp(abs)));

// The harness guard and the settings file that wires it in: a write there can switch the guard off.
export const writesGuard = (word, cmd, index, ctx) =>
  landings(word, cmd, index, ctx).some((abs) => abs !== UNKNOWN && isGuardPath(abs, ctx));
// A delete of the guard or of a folder holding it (`.claude`, the repository): a write INTO such a folder is no threat,
// so only the deleting rules ask this.
export const deletesGuard = (word, cmd, index, ctx) =>
  landings(word, cmd, index, ctx).some((abs) => abs !== UNKNOWN && holdsGuard(abs, ctx));

// The destinations of cp / mv / install / ln (the last operand, or -t DIR), tee (every operand)
// and dd (of=PATH), read one command at a time.
export const copyTargets = (cmd) => copyWrites(cmd).map((w) => w.target);
export function copyWrites(cmd) {
  const out = [];
  for (const found of String(cmd).matchAll(/(?:^|[;&|(]\s*|\s)(cp|mv|install|ln|tee|dd)\s+([^;&|\n)]*)/g)) {
    const m = Object.assign([...found], { index: found.index + found[0].indexOf(found[1]) });   // at the command word
    const words = m[2].trim().split(/\s+/).map((w) => w.replace(/^["']|["']$/g, '')).filter(Boolean);
    if (m[1] === 'dd') {
      out.push(...words.filter((w) => w.startsWith('of=')).map((w) => ({ target: w.slice(3), index: m.index })));
      continue;
    }
    const operands = [];
    for (let i = 0; i < words.length; i++) {
      const w = words[i];
      if (w === '-t' || w === '--target-directory') { if (words[i + 1]) out.push({ target: words[++i], index: m.index }); continue; }
      if (w.startsWith('--target-directory=')) { out.push({ target: w.slice(19), index: m.index }); continue; }
      if (!w.startsWith('-') && !/^[<>]/.test(w)) operands.push(w);
    }
    if (m[1] === 'tee') out.push(...operands.map((target) => ({ target, index: m.index })));
    else if (operands.length > 1) out.push({ target: operands[operands.length - 1], index: m.index });
  }
  return out;
}
