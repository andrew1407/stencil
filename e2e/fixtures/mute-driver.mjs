// A stand-in for the desktop pairing driver (helpers/desktop/driver.js), for the teardown spec: it says
// it is ready and answers each JSON line with one, but never answers `mute`; `--silent` never says it
// is ready, and `--stubborn` ignores `quit` and the end of its input, so only a kill ends it.
import readline from 'node:readline';

const flag = (name) => process.argv.includes(name);
const say = (answer) => process.stdout.write(`${JSON.stringify({ ok: true, ...answer })}\n`);

if (flag('--stubborn')) setInterval(() => {}, 1000);
if (!flag('--silent')) say({ ready: true });
readline.createInterface({ input: process.stdin }).on('line', (line) => {
  const { cmd } = JSON.parse(line);
  if (cmd === 'quit') { if (!flag('--stubborn')) process.exit(0); return; }
  if (cmd !== 'mute') say({ echo: cmd });
});
