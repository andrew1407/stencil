// One console line against the facade: echo, parse, the secret words (CLI mode, slashed only),
// the table lookup, then the handler, whose lines and error print through the host. Shared by
// the console window and the CLI stage; the twin of cli/src/console/dispatch.zig.
import { parseCommandLine, splitWords, parseConnectArgs } from './grammar.js';
import { commandOf, completions } from './table.js';
import { createHandlers } from './handlers.js';

const MAX_HISTORY = 50;   // line_edit/history.zig: the last 50 lines, a repeat of the newest once
// A line that types a secret is shown masked and recalled without it (llm/key.zig): `/llm key
// <value>` as `/llm key ••••••••` and bare `/llm key`; `/connect <url> <token>` with each token
// as `••••••••` and recalled as its URLs alone (a recalled connect takes the saved credential).
const MASK = '••••••••';
// Split as the handler splits (a comma separates too), so every spelling it takes as a secret is masked.
const maskOf = (row, arg) => {
  if (row?.name === 'llm') {
    const [word, value] = splitWords(arg);
    return value !== undefined && word.toLowerCase() === 'key' ? { echo: `/llm key ${MASK}`, history: '/llm key' } : null;
  }
  if (row?.name !== 'connect') return null;
  const targets = parseConnectArgs(arg);
  if (!targets.some((t) => t.token != null)) return null;
  const words = (withToken) => targets.flatMap((t) => (withToken && t.token != null ? [t.url, MASK] : [t.url]));
  return { echo: ['/connect', ...words(true)].join(' '), history: ['/connect', ...words(false)].join(' ') };
};

const linesOf = (out) => (out == null ? [] : Array.isArray(out) ? out : [out]);

export const createInterpreter = ({ app, host, extra = {}, stencil = null }) => {
  // The facade lands after the windows are wired, so the handlers bind on the first line typed.
  let handlers = null;
  const handlersNow = () => (handlers ??= createHandlers({ app, stencil: stencil ?? globalThis.window?.stencil, extra }));
  const past = [];
  let cursor = 0;

  const run = async (line) => {
    const text = String(line ?? '').trim();
    if (!text) return;
    const { word, arg, slashed } = parseCommandLine(text);
    // The echo as the Zig console prints it: the prompt and a known command's word in the accent,
    // the arguments plain; a secret word's line whole in gold.
    const secret = slashed && host.cliMode() && !!host.isSecret?.(word);
    const row = secret ? null : commandOf(word, { cliMode: host.cliMode() });
    const masked = maskOf(row, arg);
    const shown = masked ? masked.echo : text;
    const head = shown.slice(0, shown.search(/\s/) < 0 ? shown.length : shown.search(/\s/));
    if (secret) host.print([`> ${text}`], 'secret');
    else host.print([{ text: `> ${shown}`, head: row ? `> ${head}` : '> ' }], 'echo');
    const kept = masked ? masked.history : text;
    if (past.at(-1) !== kept) past.push(kept);
    if (past.length > MAX_HISTORY) past.shift();
    cursor = past.length;
    try {
      if (slashed && host.cliMode() && host.secret(word)) return;
      if (!row) { host.print([`error: unknown command '${word}' — type 'help' for the command list`], 'error'); return; }
      const out = await handlersNow()[row.name](arg, host);
      const lines = linesOf(out);
      if (lines.length && typeof lines[0] === 'object') host.print(lines, 'help');
      else if (lines.length) host.print(lines, 'plain');
    } catch (err) {
      host.print([`error: ${err?.message ?? err}`], 'error');
    } finally {
      host.statusChanged?.();   // the header reads the picture again, as the Zig screen's does each frame
    }
  };

  // Tab, as line_edit/editing.zig completes: only the first word; one match fills it in with a
  // space after, several extend to their common prefix, an ambiguous one lists them. Null = as typed.
  const complete = (line) => {
    const typed = String(line ?? '');
    if (/\s/.test(typed)) return null;
    const slash = typed.startsWith('/') ? '/' : '';
    const base = typed.slice(slash.length).toLowerCase();
    const names = completions(base, { cliMode: host.cliMode() });
    if (!names.length) return null;
    if (names.length === 1) return `${slash}${names[0]} `;
    let lcp = names[0];
    for (const n of names) { let i = 0; while (i < lcp.length && i < n.length && lcp[i] === n[i]) i++; lcp = lcp.slice(0, i); }
    if (lcp.length > base.length) return `${slash}${lcp}`;
    host.print([names.map((n) => `/${n}`).join('  ')], 'plain');
    return null;
  };

  // What the line being typed is, for the prompt's colour (line_edit/render.zig): a known
  // command's word wears the accent, a secret word gold, anything else nothing.
  const classify = (line) => {
    const { word, slashed } = parseCommandLine(String(line ?? ''));
    if (!word) return '';
    if (slashed && host.cliMode() && host.isSecret?.(word)) return 'secret';
    return commandOf(word, { cliMode: host.cliMode() }) ? 'cmd' : '';
  };

  const history = {
    up: () => { if (cursor > 0) cursor--; return past[cursor] ?? ''; },
    down: () => { if (cursor < past.length) cursor++; return past[cursor] ?? ''; },
    atEnd: () => cursor >= past.length,
    get entries() { return [...past]; },
  };

  return { run, complete, classify, history, handlerNames: () => Object.keys(handlersNow()) };
};
