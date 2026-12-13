// Bash rules for the guard: hard denies for destructive, exfiltrating or secret-reading
// commands, soft asks for the medium-risk ones, allow for the rest.

import { allow, ask, deny } from '../verdict.mjs';
import { shellMask } from './mask.mjs';
import { rmDecision } from './rm.mjs';
import { secretDecision } from './secrets.mjs';
import { copyWrites, redirectWrites, writesGuard, writesOutside } from './writes.mjs';

// A write that lands in the guard's own files, a `mv` out of them, or an in-place editor naming them.
const IN_PLACE = /\b(?:sed\s+(?:-\S+\s+)*-\S*i|perl\s+(?:-\S+\s+)*-\S*i|truncate|chmod|chown|patch|git\s+(?:checkout|restore|apply|stash|mv))\b/;
// `.claude` itself counts: moving or checking out the whole folder replaces the guard as surely as editing it.
const GUARD_WORD = /\.claude(?:\/(?:hooks(?:\/|\b)|settings(?:\.local)?\.json)|\/?(?![\w./-]))/;
function editsGuard(c, ctx) {
  if ([...redirectWrites(c), ...copyWrites(c)].some((w) => writesGuard(w.target, c, w.index, ctx))) return true;
  return statementsOf(c).some((stmt) => GUARD_WORD.test(stmt) && (IN_PLACE.test(stmt) || /^mv\b/.test(stmt)));
}

export function bashDecision(cmd, ctx) {
  const c = String(cmd);

  // ---- hard denies: irreversible / destructive / exfiltration ----
  if (/:\s*\(\s*\)\s*\{\s*:\s*\|\s*:\s*&\s*\}\s*;\s*:/.test(c.replace(/\s+/g, ' '))) {
    return deny('fork bomb');
  }
  if (/\bdd\b[^\n]*\bof=\s*\/dev\//.test(c) || /\bmkfs(\.\w+)?\b/.test(c) || />\s*\/dev\/(sd|nvme|disk|hd|mmcblk)/.test(c)) {
    return deny('raw write to a disk device');
  }
  if (/\b(curl|wget|fetch)\b[^|]*\|\s*(sudo\s+)?(sh|bash|zsh|dash|ksh|fish|python3?|node|ruby|perl|pwsh|powershell)\b/i.test(c)) {
    return deny('pipes network content straight into a shell/interpreter');
  }
  if (/\bRemove-Item\b[^\n]*-Recurse/i.test(c) || /\brmdir\b[^\n]*\/s\b/i.test(c) ||
      /\bdel\b[^\n]*\/s\b/i.test(c) || /\bformat\b\s+[a-z]:/i.test(c)) {
    return deny('recursive Windows delete / drive format');
  }
  const rm = rmDecision(c, ctx);
  if (rm && rm.decision === 'deny') return rm;
  const secret = secretDecision(c, ctx);
  if (secret) return secret;
  if (rm) return rm;

  // ---- soft asks: medium-risk, confirm case-by-case, judged on each statement's own command word ----
  const soft = statementsOf(c).map(softAsk).find(Boolean);
  if (soft) return ask(soft);
  // redirected write to a path outside the repo (and not a device/tmp)
  if (redirectWrites(c).some((w) => writesOutside(w.target, c, w.index, ctx))) {
    return ask('redirects output to a path outside the repository');
  }
  if (copyWrites(c).some((w) => writesOutside(w.target, c, w.index, ctx))) {
    return ask('copies, moves, links or writes a file to a path outside the repository');
  }
  if (editsGuard(c, ctx)) return ask('changes the harness guard or the settings that wire it in');
  return allow();
}

// Each simple command with quoted text blanked and what stands before its command word dropped (`VAR=x`, `nice`, `time`,
// `env`, `nohup`, a shell keyword such as `then`), so a word in a grep pattern or a commit message is never read as a
// command. A shell handed a script (`sh -c`, `eval`) is read unmasked.
const SPLIT = /&&|\|\||[;|\n&(){}`]|\$\(/;
const WRAPPER = /^(?:\s*(?:[A-Za-z_]\w*=\S*|nice(?:\s+-n\s*-?\d+)?|time(?:\s+-p)?|command|exec|env(?:\s+-i)?|nohup|setsid|caffeinate(?:\s+-\w+)*|timeout\s+\S+|stdbuf(?:\s+-\S+)+|xargs(?:\s+-\S+)*|if|then|else|elif|do|while|until|!)\s+)*/;
function statementsOf(cmd) {
  const masked = shellMask(cmd);
  const handed = /\b(?:sh|bash|zsh|dash)\s+(?:-\w+\s+)*-c\b|\beval\b/.test(masked);
  return (handed ? String(cmd).split(/["']/).flatMap((s) => s.split(SPLIT)) : masked.split(SPLIT)).map((s) => s.replace(WRAPPER, '').trim()).filter(Boolean);
}

const GIT = String.raw`^git(?:\s+-[Cc]\s+\S+)*\s+`;
const SOFT = [
  [/^sudo\b/, 'runs with sudo'],
  [/^(?:brew|apt|apt-get|dnf|yum|pacman|gem|choco|winget)\s+(?:-\S+\s+)*install\b/i, 'installs packages'],
  [/^(?:npm|pnpm|yarn)\s+(?:-\S+\s+)*(?:install|i|add)\s+(?:-\S+\s+)*[^-\s]/, 'installs packages'],
  [/^(?:pip3?|python3?\s+-m\s+pip)\s+install\b/, 'installs packages'],
  [/^cargo\s+(?:add|install)\b/, 'installs packages'],
  [/^go\s+(?:install|get)\b/, 'installs packages'],
  [/^dotnet\s+(?:add\b.*\bpackage\b|tool\s+install\b)/, 'installs packages'],
  // force-push first, so the prompt names the history rewrite rather than a plain push
  [new RegExp(`${GIT}push\\b.*(?:--force-with-lease|--force\\b|\\s-f\\b)`), 'git push --force rewrites remote history'],
  [new RegExp(`${GIT}push\\b`), 'git push'],
  [/^\S*stencil\b.*\s--remote-update\b/, '--remote-update overwrites a shared server project'],
  [new RegExp(`${GIT}reset\\s+--hard\\b`), 'git reset --hard discards changes'],
  [new RegExp(`${GIT}clean\\s+-[a-z]*f`, 'i'), 'git clean -f deletes untracked files'],
  [new RegExp(`${GIT}checkout\\s+(?:--|\\.)`), 'git checkout discards local changes'],
  // `-D` only: `git branch -d` refuses to drop unmerged work, `-D` does not
  [new RegExp(`${GIT}branch\\b.*\\s-D\\b`), 'git branch -D deletes an unmerged branch'],
  [new RegExp(`${GIT}stash\\s+(?:drop|clear)\\b`), 'git stash drop/clear discards stashed work'],
  // `down -v` removes the named volumes: the local Postgres the server/e2e stack keeps its data in
  [/^docker(?:-compose|\s+compose)\b.*\bdown\b.*(?:\s-[a-zA-Z]*v\b|--volumes\b)/, "destroys a docker volume (the local database's data)"],
  [/^docker\s+volume\s+rm\b/, "destroys a docker volume (the local database's data)"],
  [/^(?:crontab|launchctl|schtasks|systemctl)\b/, 'schedules/daemonizes a process'],
];
// A command named by its path (`/usr/bin/git`) is judged by its name too.
const named = (stmt) => stmt.replace(/^\S*\/(?=[\w.-]+(?:\s|$))/, '');
const softAsk = (stmt) => SOFT.find(([re]) => re.test(stmt) || re.test(named(stmt)))?.[1];
