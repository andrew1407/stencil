// Captures usecases/docs/vscode-extension/img/* from a real VS Code running the extension out of
// the tree (--extensionDevelopmentPath), driven over its Chromium debug port. One launch per
// theme the shots ask for; constants live in config/vscodeExtension.json.
//   node usecases/capture-runner/vscodeExtension.mjs [--only <name>]
import fs from 'node:fs';
import path from 'node:path';
import { VsCodeHost, WORKSPACE } from './lib/vscodeHost.mjs';
import { samplePicture } from './lib/sampleMedia.mjs';
import { makeActionSteps } from './vscode/actionSteps.mjs';
import { PARK, config, runner, still } from './vscode/view.mjs';
import { CHECK_STEPS, STC_STEPS } from './vscode/stcSteps.mjs';
import { CLI_STEPS } from './vscode/cliSteps.mjs';
import { EMIT_STEPS } from './vscode/emitSteps.mjs';
import { API_STEPS, HINT_STEPS, PALETTE_STEPS } from './vscode/apiSteps.mjs';
import { CONSOLE_STEPS } from './vscode/consoleSteps.mjs';
import { MARKDOWN_STEPS } from './vscode/markdownSteps.mjs';

const STEPS = Object.freeze([
  ...STC_STEPS,
  ...PALETTE_STEPS,
  ...CLI_STEPS,
  ...EMIT_STEPS,
  ...API_STEPS,
  ...makeActionSteps({ config, runner, still }),
  ...HINT_STEPS,
  ...CONSOLE_STEPS,
  ...CHECK_STEPS,
  ...MARKDOWN_STEPS,
]);

// One VS Code per theme, dark first: a colour theme is a launch-time setting.
for (const theme of ['dark', 'light']) {
  const steps = STEPS.filter((step) => runner.wanted(step.name) && runner.themeOf(step.name) === theme);
  if (!steps.length) continue;
  console.log(`vscode extension, ${theme}`);
  const host = await VsCodeHost.launch(config, theme);
  // The picture the scripts open: the cat lib/sampleMedia.mjs renders, as `samples.picture`. Made
  // after the launch, whose prepare wipes the neutral root the render lands under.
  const cat = await samplePicture();
  fs.copyFileSync(cat.file, path.join(WORKSPACE(config), config.get('samples.picture')));
  await host.page.mouse.move(PARK.x, PARK.y);
  await runner.play(steps, { host, page: host.page });
  await host.stop();
}
await runner.finish();
