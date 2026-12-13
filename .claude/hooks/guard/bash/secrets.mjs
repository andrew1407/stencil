// The guard's secret rules for Bash: a command that names a secret path reads it, unless it only
// lists or tests it; a secret or the whole environment beside a network sink is exfiltration.

import fs from 'node:fs';
import { resolveAbs } from '../paths.mjs';
import { deny } from '../verdict.mjs';
import { shellMask } from './mask.mjs';

const NETWORK_SINK = /\b(curl|wget|nc|ncat|netcat|scp|rsync|sftp|ftp|telnet|sendmail|Invoke-WebRequest|Invoke-RestMethod)\b/i;
// Consulted only together with commandTouchesSecret, so `grep foo src/` stays allowed.
// `(?<!\.)env` keeps the bare `env` command from matching the ".env" token.
const SECRET_READERS = /\b(cat|bat|head|tail|less|more|strings|xxd|od|hexdump|base64|type|Get-Content|gc|grep|egrep|fgrep|rg|sed|awk|perl|python3?|node|jq|sort|cp|mv|printenv|(?<!\.)env)\b/i;

// Secret path tokens, matched inside one shell word at a time.
const SECRET_TOKENS = [
  /(^|\/)\.env(\.(?!(example|sample|template|dist)$)[\w.-]+)?$/gi, // .env, .env.local — not .env.example
  /\bid_(rsa|ed25519|dsa|ecdsa)\b/g,
  /\.(pem|key|p12|pfx|jks|keystore)$/gi,
  /(^|\/)\.(ssh|aws|gnupg)(\/|$)/g,   // the folder itself too: `grep -r . ~/.ssh`, `cd ~/.ssh`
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
// The whole environment printed: `printenv`, `export -p`, or a bare `env` / `set` feeding a pipe or a substitution.
const ENV_DUMP = /\bprintenv\b|\bexport\s+-p\b|\bdeclare\s+-x\b|(?:^|[;&|(`\n]|\$\()\s*(?:env|set)\s*[|)`]/;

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

export function secretDecision(c, ctx) {
  if (ENV_DUMP.test(shellMask(c)) && NETWORK_SINK.test(c)) return deny('sends the environment over the network');
  if (!commandTouchesSecret(c, ctx)) return null;
  if (NETWORK_SINK.test(c)) return deny('sends a secret/credential over the network');
  if (SECRET_READERS.test(c)) return deny('reads or copies a secret/credential file');
  // A listing is harmless on its own; piped onward, its names are handed to whatever reads them (`ls F | xargs nl`).
  const parts = c.split(/(&&|\|\||[;|\n])/);
  const listed = parts.every((seg, i) => i % 2 === 1 || !commandTouchesSecret(seg, ctx) ||
    (METADATA_ONLY.test(seg) && parts[i + 1] !== '|'));
  return listed ? null : deny('reads or copies a secret/credential file');
}
