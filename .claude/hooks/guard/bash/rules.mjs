// Bash rules for the guard: hard denies for destructive, exfiltrating or secret-reading
// commands, soft asks for the medium-risk ones, allow for the rest.

import fs from 'node:fs';
import { isOutsideRepo, isTmp, resolveAbs } from '../paths.mjs';
import { allow, ask, deny } from '../verdict.mjs';
import { cwdsAt } from './cwd.mjs';
import { shellMask } from './mask.mjs';
import { expandVars, varsAt } from './vars.mjs';

export { shellMask };

const NETWORK_SINK = /\b(curl|wget|nc|ncat|netcat|scp|rsync|sftp|ftp|telnet|sendmail|Invoke-WebRequest|Invoke-RestMethod)\b/i;
// Consulted only together with commandTouchesSecret, so `grep foo src/` stays allowed.
// `(?<!\.)env` keeps the bare `env` command from matching the ".env" token.
const SECRET_READERS = /\b(cat|bat|head|tail|less|more|strings|xxd|od|hexdump|base64|type|Get-Content|gc|grep|egrep|fgrep|rg|sed|awk|perl|python3?|node|jq|sort|cp|mv|printenv|(?<!\.)env)\b/i;

// Secret path tokens, matched inside one shell word at a time.
const SECRET_TOKENS = [
  /(^|\/)\.env(\.(?!(example|sample|template|dist)$)[\w.-]+)?$/gi, // .env, .env.local — not .env.example
  /\bid_(rsa|ed25519|dsa|ecdsa)\b/g,
  /\.(pem|key|p12|pfx|jks|keystore)$/gi,
  /(^|\/)\.(ssh|aws|gnupg)\//g,
  /\bopenInConfig\.json\b/g,
  /\.git\/config$/g,
  // credentials files only — NOT the bare word, so `grep -r credentials src/` stays allowed
  /\bcredentials\.json\b/gi, /\.git-credentials\b/gi, /\/credentials$/gi, /\/secrets\.json$/g,
  /(^|\/)\.(netrc|npmrc|pypirc)$/g, /(^|\/)\.kube\/config$/g, /(^|\/)\.config\/gh\/hosts\.yml$/g,
  /(^|\/)\.docker\/config\.json$/g,
];
const WORD_SPLIT = /[\s'"`;|&()<>=,{}[\]]+/;
// Commands that name a secret file without reading its bytes.
const METADATA_ONLY = /^\s*(?:(?:ls|test|git\s+(?:check-ignore|ls-files|status|rm\s+--cached))\b|\[\s)[^<>$`]*$/;

// A token counts only in a path-shaped word: one holding a `/`, one the token starts, or one
// naming a file that exists — so `SHELL.env` or `variable.other.key` in a one-liner do not.
function commandTouchesSecret(cmd, ctx) {
  if (/\bgcloud\b/.test(cmd)) return true;
  const exists = ctx.exists || fs.existsSync;
  return cmd.split(WORD_SPLIT).some((raw) => {
    const word = raw.replace(/^@/, '');
    return SECRET_TOKENS.some((re) => [...word.matchAll(re)].some((m) =>
      word.includes('/') || m.index === 0 || exists(resolveAbs(word, ctx))));
  });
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
  // rm targeting a root/home path
  const rm = c.match(/\brm\b([^\n;|&]*)/);
  if (rm) {
    const args = rm[1];
    const recursive = /(^|\s)-[a-z]*r/i.test(args) || /--recursive/i.test(args);
    const catastrophic = /(^|\s)(\/|\/\*|~|~\/|\$HOME|\$\{HOME\}|\.\.)(\s|$)/.test(args) || /--no-preserve-root/.test(args);
    if (catastrophic) return deny('recursive delete of a root/home path');
    const targets = args.split(/\s+/).filter((a) => a && !a.startsWith('-'));
    if (recursive && targets.some((t) => writesOutside(t, c, rm.index, ctx))) {
      return ask('recursive force-delete outside the repository');
    }
  }
  // secret handling: any command that names a secret path reads it, unless it only lists or tests it
  if (commandTouchesSecret(c, ctx)) {
    if (NETWORK_SINK.test(c)) return deny('sends a secret/credential over the network');
    const touching = c.split(/&&|\|\||[;|\n]/).filter((seg) => commandTouchesSecret(seg, ctx));
    if (SECRET_READERS.test(c) || !touching.every((seg) => METADATA_ONLY.test(seg))) {
      return deny('reads or copies a secret/credential file');
    }
  }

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
  return allow();
}

// Each simple command with quoted text blanked and wrappers (`VAR=x`, `nice`, `time`, `env`) dropped, so a word in a
// grep pattern or a commit message is never read as a command. A shell handed a script (`sh -c`, `eval`) is read unmasked.
const SPLIT = /&&|\|\||[;|\n&(){}`]|\$\(/;
const WRAPPER = /^(?:\s*(?:[A-Za-z_]\w*=\S*|nice(?:\s+-n\s*-?\d+)?|time(?:\s+-p)?|command|exec|env(?:\s+-i)?)\s+)*/;
export function statementsOf(cmd) {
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
const softAsk = (stmt) => SOFT.find(([re]) => re.test(stmt))?.[1];

// The path of every `>` / `>>` outside quotes, read off the original command (a quoted target keeps its text).
export const redirectTargets = (cmd) => redirectWrites(cmd).map((w) => w.target);
function redirectWrites(cmd) {
  const c = String(cmd);
  const out = [];
  for (const m of shellMask(c).matchAll(/>>?/g)) {
    const t = c.slice(m.index + m[0].length).match(/^\s*(["']?)([^\s"'|;&<>]+)\1/);
    if (t) out.push({ target: t[2], index: m.index });
  }
  return out;
}

// `target` written at `index` of `cmd`, from the directory a `cd` before it moved to (cwd.mjs).
const writesOutside = (word, cmd, index, ctx) => {
  const target = expandVars(word, varsAt(cmd, index), ctx.env);
  if (/^\/dev\/(null|stdout|stderr|tty)$/.test(target)) return false;
  return cwdsAt(cmd, index, ctx).some((dir) => {
    const abs = resolveAbs(target, { ...ctx, repoRoot: dir });
    return isOutsideRepo(abs, ctx) && !isTmp(abs);
  });
};

// The destinations of cp / mv / install / ln (the last operand, or -t DIR), tee (every operand)
// and dd (of=PATH), read one command at a time.
export const copyTargets = (cmd) => copyWrites(cmd).map((w) => w.target);
function copyWrites(cmd) {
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
