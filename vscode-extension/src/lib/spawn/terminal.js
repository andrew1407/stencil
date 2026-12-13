// The one place a command line is built. A terminal IS a shell, so every argument that came
// out of a document or a picker is quoted here, for the shell the user actually runs.
import { DEFAULT_KIND, UNTYPEABLE, shellFor, shellKind } from './shellQuote.js';

const TERMINAL_NAME = 'Stencil';

const quoteArg = (value, kind = DEFAULT_KIND) => {
  const { quote, safe } = shellFor(kind), text = String(value ?? '');
  return text !== '' && safe.test(text) ? text : quote(text);
};

const commandLine = (cli, args = [], kind = DEFAULT_KIND) => {
  const head = quoteArg(cli, kind);
  const lead = head === String(cli ?? '') ? '' : shellFor(kind).lead;
  return [`${lead}${head}`, ...args.map((arg) => quoteArg(arg, kind))].join(' ');
};

// The shell family a terminal was opened with; changing the default shell later never reaches it.
const openedWith = new WeakMap();

// Looked up by name, so a window reload finds the terminal the last session made.
const reuseTerminal = (vscode, cwd) => {
  const existing = vscode.window.terminals.find((t) => t.name === TERMINAL_NAME);
  if (existing) return existing;
  const terminal = vscode.window.createTerminal({ name: TERMINAL_NAME, cwd });
  openedWith.set(terminal, shellKind(vscode.env?.shell));
  return terminal;
};

const kindOf = (vscode, terminal) => openedWith.get(terminal)
  ?? shellKind(terminal.creationOptions?.shellPath || vscode.env?.shell);

// Null, with the reason shown, when a path holds a character no shell quoting keeps literal.
const runInTerminal = (vscode, { cli, args, cwd }) => {
  if ([cli, cwd, ...args].some((part) => UNTYPEABLE.test(String(part ?? '')))) {
    vscode.window.showErrorMessage('A path with a control character or a line break cannot be run in a terminal');
    return null;
  }
  const terminal = reuseTerminal(vscode, cwd);
  const kind = kindOf(vscode, terminal);
  terminal.show(true);
  if (cwd) terminal.sendText(`${shellFor(kind).cd} ${quoteArg(cwd, kind)}`);
  terminal.sendText(commandLine(cli, args, kind));
  return terminal;
};

export { TERMINAL_NAME, commandLine, quoteArg, reuseTerminal, runInTerminal };
