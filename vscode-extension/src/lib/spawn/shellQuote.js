// Quoting per shell family, because VS Code's terminal is whichever shell the user picked.
// PowerShell doubles a quote and evaluates a quoted command word; cmd.exe has no escape at
// all and needs `cd /d` to change drive; fish escapes inside single quotes; the rest is POSIX.

const SAFE_POSIX = /^[A-Za-z0-9_@%+=:,./-]+$/;
// fish expands a leading % (process expansion) where a POSIX shell does not.
const SAFE_FISH = /^[A-Za-z0-9_@+=:,./-]+$/;

// cmd.exe expands %NAME% even inside quotes and splits an argument on , and =; PowerShell
// reads a leading @ as splatting and a , as a list. Anything else is quoted.
const SAFE_CMD = /^[A-Za-z0-9_@+:./-]+$/;
const SAFE_PS = /^[A-Za-z0-9_+=:./-]+$/;

/* `lead` is what PowerShell needs before a quoted command word, which it would otherwise
 * print as a string. A " cannot be escaped inside a cmd.exe quoted string and is illegal in a
 * Windows path, so it is dropped; a % is closed out of the quotes as ^%, which breaks the
 * %NAME% match, and the program's argv parser joins the quoted runs back into one argument. */
const SHELLS = Object.freeze({
  posix: Object.freeze({
    safe: SAFE_POSIX, cd: 'cd', lead: '',
    quote: (text) => `'${text.split("'").join("'\\''")}'`,
  }),
  // Inside fish single quotes \\ and \' are escapes, so both are backslashed, never closed out.
  fish: Object.freeze({
    safe: SAFE_FISH, cd: 'cd', lead: '',
    quote: (text) => `'${text.replace(/[\\']/g, '\\$&')}'`,
  }),
  // PowerShell ends a single-quoted string on ' and on U+2018, U+2019, U+201A, U+201B alike.
  powershell: Object.freeze({
    safe: SAFE_PS, cd: 'cd', lead: '& ',
    quote: (text) => `'${text.replace(/['\u2018\u2019\u201a\u201b]/g, '$&$&')}'`,
  }),
  cmd: Object.freeze({
    safe: SAFE_CMD, cd: 'cd /d', lead: '',
    quote: (text) => text.split('"').join('').split('%').map((run) => `"${run}"`).join('^%'),
  }),
});

const DEFAULT_KIND = 'posix';

// A terminal reads its input as keys: a line break submits and a control character edits the
// line, inside quotes too, so no quoting holds one (C0, DEL, C1 and the two line separators).
const UNTYPEABLE = /[\u0000-\u001f\u007f-\u009f\u2028\u2029]/;

// Windows with nothing reported is PowerShell, the default terminal there.
const shellKind = (shell) => {
  const name = String(shell ?? '').toLowerCase();
  if (!name) return process.platform === 'win32' ? 'powershell' : DEFAULT_KIND;
  if (/(^|[\\/])(pwsh|powershell)(\.exe)?$/.test(name)) return 'powershell';
  if (/(^|[\\/])cmd(\.exe)?$/.test(name)) return 'cmd';
  if (/(^|[\\/])fish(\.exe)?$/.test(name)) return 'fish';
  return DEFAULT_KIND;
};

const shellFor = (kind) => SHELLS[kind] ?? SHELLS[DEFAULT_KIND];

export { DEFAULT_KIND, SAFE_CMD, SAFE_FISH, SAFE_POSIX, SAFE_PS, SHELLS, UNTYPEABLE, shellFor, shellKind };
