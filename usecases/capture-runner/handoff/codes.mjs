// The browser peers' side of handoff/values.py: a value the console hands over, once written whole, and one
// handed back the same way (written beside, then renamed into place).
import fs from 'node:fs';
import path from 'node:path';

export const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

export async function taken(dir, name, timeoutMs) {
  const file = path.join(dir, name);
  for (const end = Date.now() + timeoutMs; Date.now() < end; await sleep(100)) {
    if (fs.existsSync(file)) return fs.readFileSync(file, 'utf8').trim();
  }
  throw new Error(`the console never handed over ${name}`);
}

export function given(dir, name, text) {
  fs.writeFileSync(path.join(dir, `${name}.part`), text);
  fs.renameSync(path.join(dir, `${name}.part`), path.join(dir, name));
}
