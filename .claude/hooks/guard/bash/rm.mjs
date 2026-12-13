// The guard's rule for `rm`: every rm the command runs, with its quotes read off — a root or home
// path denies; a recursive delete outside the repository, or of a path the guard cannot read, asks.

import { ask, deny } from '../verdict.mjs';
import { shellMask } from './mask.mjs';
import { expandVars, varsAt } from './vars.mjs';
import { deletesGuard, writesOutside } from './writes.mjs';

const HOME = String.raw`(?:~|\$HOME|\$\{HOME\})`;
// `/`, `/.`, `//`, `~`, `~/.` and their `*` — read before AND after the command's own variables are filled in.
const CATASTROPHIC = new RegExp(`^(?:/+(?:\\./*)?|/+\\*|${HOME}(?:/+(?:\\./*)?)?|${HOME}/+\\*|\\.\\.|\\.\\./?\\*?)$`);
// A variable the command did not set itself (a leading $HOME is read by the path rules).
const UNREAD = /\$|`/;

// Each `rm` at a command word (not `git rm`, not a word inside quotes) with its operands, quotes dropped. Called by its
// path (`/bin/rm`, `./rm`, `~/bin/rm`) it is still rm.
const RM_WORD = /(?<![\w./~-])(?:(?:\.{1,2}|~)?(?:\/[\w.+-]+)*\/)?rm(?=\s|$)/g;
function rmCalls(cmd) {
  const c = String(cmd);
  const masked = shellMask(c);
  const out = [];
  for (const m of masked.matchAll(RM_WORD)) {
    if (/\bgit(?:\s+-[Cc]\s+\S+)*\s+$/.test(masked.slice(0, m.index))) continue;
    const end = masked.slice(m.index).search(/[\n;|&)]/);
    const args = c.slice(m.index + m[0].length, end < 0 ? c.length : m.index + end);
    out.push({ index: m.index, words: args.trim().split(/\s+/).filter(Boolean).map((w) => w.replace(/["']/g, '')) });
  }
  return out;
}

export function rmDecision(cmd, ctx) {
  let soft = null;
  for (const { index, words } of rmCalls(cmd)) {
    const flags = words.filter((w) => w.startsWith('-'));
    const targets = words.filter((w) => !w.startsWith('-'));
    const named = targets.map((t) => expandVars(t, varsAt(cmd, index), ctx.env));
    const home = ctx.env?.HOME && String(ctx.env.HOME).replace(/\/+$/, '');
    const isHome = (t) => !!home && t.replace(/\/+(?:\.\/*)?$/, '') === home;
    if (flags.includes('--no-preserve-root') || [...targets, ...named].some((t) => CATASTROPHIC.test(t) || isHome(t))) {
      return deny('recursive delete of a root/home path');
    }
    if (targets.some((t) => deletesGuard(t, cmd, index, ctx))) soft ??= ask('deletes the harness guard, the settings that wire it in, or a folder holding them');
    if (!flags.some((f) => /^-[a-z]*r/i.test(f) || f === '--recursive')) continue;
    if (named.some((t) => UNREAD.test(t.replace(new RegExp(`^${HOME}(?=$|/)`), '')))) {
      soft ??= ask('recursive delete of a path the guard cannot read (an unset variable or a substitution)');
    }
    if (targets.some((t) => writesOutside(t, cmd, index, ctx))) soft ??= ask('recursive force-delete outside the repository');
  }
  return soft;
}
