// Photographs the CLI's and pystencil's terminal scenes, headless: cli_sessions.py records the real
// binaries in a pseudo-terminal and writes HTML stills and timed frames; this starts the canned
// assistant and reaches the collaboration server those scenes use, then shoots the pages.
//   node usecases/capture-runner/cliTerminal.mjs [cli|pystencil] [--only <name>[,<name>…]]
import { spawn } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';
import { pathToFileURL } from 'node:url';
import { chromium } from './lib/playwright.mjs';
import { loadCaptureConfig } from './lib/captureConfig.mjs';
import { CAPTURE, outDir, scratchPath } from './lib/paths.mjs';
import { makeShotRunner } from './lib/shot/runner.mjs';
import { castToGif, pairToGif, quantizePng } from './lib/gifTools.mjs';
import { startLlmStub } from './lib/llmStub.mjs';
import { startCollab } from './lib/collab.mjs';
import { startAppServer, startMediaServer } from './lib/servers.mjs';
import { samplePicture } from './lib/sampleMedia.mjs';
import { startBrowserPeer } from './handoff/browserPeer.mjs';
import { maskDevice } from './lib/deviceName.mjs';

// The arrow lib/shot/pointer.mjs draws, for a frame just after a click on a terminal cell.
const ARROW = '<svg width="22" height="30"><path d="M2 2 L2 24 L8 18.5 L12 27.5 L15.5 26 L11.6 17.2 L19.5 17.2 Z" '
  + 'fill="#fff" stroke="#111" stroke-width="1.6" stroke-linejoin="round"/></svg>';
const pointAt = (page, [row, col]) => page.evaluate(([r, c, svg]) => {
  const term = document.querySelector('.term');
  const pre = term.querySelector('pre');
  const probe = pre.appendChild(document.createElement('span'));
  probe.textContent = 'M';
  const cell = probe.getBoundingClientRect();
  probe.remove();
  const at = pre.getBoundingClientRect(), origin = term.getBoundingClientRect();
  const mark = term.appendChild(document.createElement('div'));
  mark.innerHTML = svg;
  mark.style.cssText = `position:absolute;left:${at.left - origin.left + (c - 0.5) * cell.width}px;`
    + `top:${at.top - origin.top + (r - 0.5) * cell.height}px`;
  term.style.position = 'relative';
}, [row, col, ARROW]);

// A GIF frame is shot opaque: a transparent pixel keeps the encoder from storing only
// what changed, and every frame then weighs a whole picture.
const photograph = async (page, html, png, { opaque = false, pointer = null } = {}) => {
  fs.writeFileSync(html, maskDevice(fs.readFileSync(html, 'utf8')));
  await page.goto(pathToFileURL(html).href);
  if (pointer) await pointAt(page, pointer);
  await page.locator('.term').screenshot({ path: png, omitBackground: !opaque });
};

// cli_sessions.py records the scenes; the canned assistant answers from this very process, so the
// recorder runs asynchronously. The picture the scenes open is the cat lib/sampleMedia.mjs renders,
// copied in as a file and served on `sessions.mediaPort` for the scenes that load it by link. What a server scene created is deleted again afterwards, and a pairing
// scene's browser (handoff/browserPeer.mjs, one act per scene) waits beside it and leaves once the recorder is done.
async function record(app, config, scenes) {
  const cat = await samplePicture();
  const mediaPort = config.get('sessions.mediaPort');
  const media = mediaPort ? await startMediaServer(path.dirname(cat.file), mediaPort) : null;
  const stub = await startLlmStub();
  for (const scene of scenes) for (const plan of scene.plans ?? []) stub.queue(config.stubPlan(plan));
  const collab = scenes.some((scene) => scene.server) ? await startCollab(config) : null;
  const token = collab?.mint ? await collab.mint() : '';
  const paired = scenes.some((scene) => scene.peer);
  const appServer = paired ? await startAppServer() : null;
  const browser = paired ? await chromium.launch() : null;
  const peer = paired ? await startBrowserPeer({ browser, dir: `${config.get('sessions.root')}.handoff`,
    look: { ...config.get('sessions.peer'), picture: cat.file }, acts: scenes.filter((scene) => scene.peer).map((scene) => scene.peer) }) : null;
  peer?.done.catch((e) => console.warn(`  pairing peer: ${e.message}`));
  const recorder = spawn('python3', [path.join(CAPTURE, 'cli_sessions.py'), app, '--stub', stub.url,
    '--server', collab?.url ?? '', '--only', scenes.map((scene) => scene.name).join(',')],
  { stdio: 'inherit', env: { ...process.env, STENCIL_DOCS_SESSION_TOKEN: token, STENCIL_DOCS_PICTURE: cat.file,
    STENCIL_DOCS_PICTURE_URL: media?.url(path.basename(cat.file)) ?? '' } });
  const code = await new Promise((resolve) => recorder.on('exit', resolve));
  await peer?.stop();
  await browser?.close();
  appServer?.stop();
  media?.stop();
  for (const name of token ? config.get('sessions.serverNames') ?? [] : []) {
    const auth = { Authorization: `Bearer ${token}` };
    const { projects } = await (await fetch(`${collab.url}/projects`, { headers: auth })).json();
    for (const p of projects.filter((project) => project.name === name)) {
      await fetch(`${collab.url}/projects/${p.id}`, { method: 'DELETE', headers: auth });
    }
  }
  await stub.close();
  await collab?.stop();
  if (code !== 0) throw new Error(`cli_sessions.py ${app} exited ${code}`);
}

// A still is one page; a clip a folder of frames with the moment each was painted; a kept file
// is what a command wrote, shown as it is.
async function photographAll(config, runner, source) {
  const browser = await chromium.launch();
  const { width, height, scaleFactor } = config.get('page');
  const page = await browser.newPage({ viewport: { width, height }, deviceScaleFactor: scaleFactor });
  for (const name of fs.readdirSync(source).filter((f) => runner.wanted(f)).sort()) {
    const at = path.join(source, name);
    if (name.endsWith('.html')) {
      const png = path.join(runner.out, name.replace(/\.html$/, '.png'));
      await photograph(page, at, png);
      quantizePng(png);
      console.log(`  ${path.basename(png)}`);
    } else if (name.endsWith('.png')) {
      fs.copyFileSync(at, path.join(runner.out, name));
      console.log(`  ${name}`);
    } else if (fs.existsSync(path.join(at, 'frames.json'))) {
      const cast = JSON.parse(fs.readFileSync(path.join(at, 'frames.json'), 'utf8'));
      for (const frame of cast.frames) {
        frame.file = path.join(at, frame.file.replace(/\.html$/, '.png'));
        await photograph(page, frame.file.replace(/\.png$/, '.html'), frame.file, { opaque: true, pointer: frame.pointer });
      }
      const gif = path.join(runner.out, `${name}.gif`), look = { ...config.gifLook, ...config.get('sessions.gif') };
      const beside = besideOf(config, name);
      if (beside) pairBeside(cast, beside, gif, look);
      else castToGif(cast, gif, look);
      console.log(`  ${name}.gif`);
    }
  }
  await browser.close();
}

// A pairing scene films its browser too (handoff/filmedPeer.mjs): the browser's cast, cut where the
// terminal's clip ends, and the side it stands on.
function besideOf(config, clip) {
  const scene = (config.get('sessions.scenes') ?? []).find((s) => s.beside && s.steps.some((step) => step.clip === clip));
  if (!scene) return null;
  const file = path.join(`${config.get('sessions.root')}.handoff`, `${scene.peer}-cast`, 'cast.json');
  if (!fs.existsSync(file)) throw new Error(`${clip}: the browser beside it filmed nothing (${file})`);
  return { side: scene.beside, cast: JSON.parse(fs.readFileSync(file, 'utf8')), look: config.get('sessions.pairGif') };
}

function pairBeside(term, { side, cast, look }, gif, base) {
  const web = { frames: cast.frames.filter((f) => f.at < term.end), end: term.end };
  const height = fs.readFileSync(term.frames[0].file).readUInt32BE(20);
  const [left, right] = side === 'left' ? [web, term] : [term, web];
  pairToGif(left, right, gif, { ...base, ...look, height });
}

async function capture(app) {
  const config = loadCaptureConfig(app);
  const runner = makeShotRunner({ config, out: outDir(app) });
  const scenes = config.get('sessions.scenes').filter((scene) => runner.wanted(scene.name));
  if (!scenes.length) return;
  const source = scratchPath(`${app}-sessions`);
  console.log(`${app} terminal sessions`);
  fs.mkdirSync(source, { recursive: true });
  for (const name of fs.readdirSync(source).filter((f) => runner.wanted(f))) {
    fs.rmSync(path.join(source, name), { recursive: true, force: true });
  }
  await record(app, config, scenes);
  await photographAll(config, runner, source);
  await runner.finish();
}

const named = process.argv[2] && !process.argv[2].startsWith('--') ? [process.argv[2]] : ['cli', 'pystencil'];
for (const app of named) await capture(app);
