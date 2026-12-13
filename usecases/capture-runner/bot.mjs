// Captures usecases/docs/bot/img/* from the real Telegram Web client talking to the bot. Semi-
// manual by design: Telegram needs a person to log in once, in a dedicated profile kept
// outside the repo, and the bot must be running (the live one, or `dotnet run` locally with
// this account on its allowlist). It never uses the bot's token, and starts the bot only on --start-bot.
//   node usecases/capture-runner/bot.mjs [--bot <username>]
//     [--profile ~/.stencil-docs-telegram] [--with-model] [--with-server [--server <url>]] [--start-bot [--stub-model]] [--keep-chat]
// --start-bot runs the bot from bot/ for the capture's length (bot/process.mjs), for when none is up;
// --stub-model (or STENCIL_DOCS_BOT_STUB=1) points that bot at the e2e LLM stub, as the other apps' shots are.
// Afterwards the chat history is cleared (--keep-chat keeps it) and a live bot told to forget (bot/cleanup.mjs).
import fs from 'node:fs';
import { chromium } from './lib/playwright.mjs';
import { loadCaptureConfig } from './lib/captureConfig.mjs';
import { startCollab } from './lib/collab.mjs';
import { expandHome, outDir, repoPath } from './lib/paths.mjs';
import { samplePicture } from './lib/sampleMedia.mjs';
import { startLlmStub } from './lib/llmStub.mjs';
import { makeShotRunner } from './lib/shot/runner.mjs';
import { openBotChat } from './bot/chat.mjs';
import { makeSamples } from './bot/samples.mjs';
import { makeBotSteps } from './bot/steps.mjs';
import { makeServerSteps } from './bot/serverSteps.mjs';
import { startBot } from './bot/process.mjs';
import { cleanUp } from './bot/cleanup.mjs';

const config = loadCaptureConfig('bot');
const runner = makeShotRunner({ config, out: outDir('bot'), quantize: true });
const waits = config.get('waits');
const arg = (flag, fallback) => {
  const at = process.argv.indexOf(flag);
  return at >= 0 ? process.argv[at + 1] : fallback;
};
// The STENCIL_BOT_NAME line of the bot's own env file; no other line of it is used, and
// `commented` says the line is there but still starts with '#'.
const botEnvName = () => {
  try {
    const lines = fs.readFileSync(repoPath('bot', '.env'), 'utf8').split('\n');
    const line = lines.find((l) => /^\s*(export\s+)?STENCIL_BOT_NAME\s*=/.test(l));
    const commented = !line && lines.some((l) => /^\s*#\s*(export\s+)?STENCIL_BOT_NAME\s*=/.test(l));
    return { name: line ? line.slice(line.indexOf('=') + 1).trim().replace(/^(["'])(.*)\1$/, '$2') : '', commented };
  } catch {
    return { name: '', commented: false };
  }
};
const fromBotEnv = botEnvName();
// The bot's @username is the operator's, never the repo's: --bot, else STENCIL_DOCS_BOT, else
// STENCIL_BOT_NAME from the environment or the bot's env file.
const bot = String(arg('--bot', process.env.STENCIL_DOCS_BOT || process.env.STENCIL_BOT_NAME || fromBotEnv.name))
  .trim().replace(/^@/, '');
if (!bot) {
  throw new Error(fromBotEnv.commented
    ? 'STENCIL_BOT_NAME in bot/.env is commented out: remove the leading # from that line'
    : 'name the bot to photograph: --bot <username>, STENCIL_DOCS_BOT, or STENCIL_BOT_NAME in bot/.env');
}
const profile = expandHome(arg('--profile', config.get('profileDir')));
// Whether the bot has a model and can reach a server is the operator's to know, so the shots
// that need either wait to be asked for; without them the images already there stay.
const startsBot = process.argv.includes('--start-bot');
const stubModel = process.argv.includes('--stub-model') || process.env.STENCIL_DOCS_BOT_STUB === '1';
if (stubModel && !startsBot) throw new Error('--stub-model needs --start-bot: only a bot this script starts can be pointed at the stub');
const withModel = stubModel || process.argv.includes('--with-model') || process.env.STENCIL_DOCS_BOT_MODEL === '1';
const withServer = process.argv.includes('--with-server');
const serverUrl = arg('--server', null);
const server = !withServer ? null
  : serverUrl ? { url: serverUrl.replace(/\/$/, ''), mint: null, stop: async () => {} }
    : await startCollab(config);

// The stub answers the chat turn, then /prompt (bot/steps.mjs order), with config/shared.json's plans.
const stub = stubModel ? await startLlmStub() : null;
for (const plan of stub ? ['botChat', 'botPrompt'] : []) stub.queue(config.stubPlan(plan));
const stubEnv = stub ? { STENCIL_LLM_PROVIDER: 'openai-compat', STENCIL_LLM_BASE_URL: `${stub.url}/v1`,
  STENCIL_LLM_MODEL: 'e2e-model', STENCIL_LLM_API_KEY: '', STENCIL_LLM_PROFILES: '' } : {};
const botProcess = startsBot ? await startBot({ env: stubEnv }) : null;

// Telegram's own dark theme follows the emulated colour scheme.
const context = await chromium.launchPersistentContext(profile, {
  headless: false, viewport: config.get('viewport'), colorScheme: runner.themeOf('chat'),
});
const page = context.pages()[0] || await context.newPage();
const chat = await openBotChat(page, { bot, waits, profile });
const started = await chat.startIfNew();
// The photo the chat edits: the cat lib/sampleMedia.mjs renders.
const { file: picture } = await samplePicture();
const samples = makeSamples(picture);

console.log('bot chat');
try {
  const ctx = await runner.play(makeBotSteps({ config, runner, chat, picture, samples, withModel, waits }), { started });
  await runner.play(makeServerSteps({ config, runner, chat, picture, server, enabled: withServer }), ctx);
} finally {
  await cleanUp(page, chat, { ownBot: Boolean(botProcess), keepChat: process.argv.includes('--keep-chat'), waits });
}
await context.close();
await server?.stop();
await botProcess?.stop();
await stub?.close();
await runner.finish();
