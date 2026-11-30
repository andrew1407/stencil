// Quoted text and heredoc bodies blanked out of a Bash command, so the guard's rules read only what the shell runs.

// `cmd` with every literal quoted string and heredoc body blanked (same length): a `<` or `>` there is data, never a
// redirect. A `$(…)` or backtick in double quotes or an unquoted heredoc still runs, so it is kept.
const RUNS = /\$\(|`/;
export function shellMask(cmd) {
  const blank = (s) => s.replace(/[^\n]/g, ' ');
  let out = String(cmd).replace(/(<<-?\s*(['"]?)(\w+)\2[^\n]*\n)([\s\S]*?)(\n[ \t]*\3[ \t]*(?:\n|$))/g,
    (m, head, q, tag, body, tail) => (q || !RUNS.test(body) ? head + blank(body) + tail : m));
  out = out.replace(/'[^']*'|"(?:\\[\s\S]|[^"\\])*"/g,
    (m) => (m[0] === '"' && RUNS.test(m) ? m : m[0] + blank(m.slice(1, -1)) + m[m.length - 1]));
  return out;
}
