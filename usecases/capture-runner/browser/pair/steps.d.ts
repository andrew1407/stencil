import type { Browser } from 'playwright';
import type { CaptureConfig } from '../../lib/captureConfig.js';
import type { ShotRunner, ShotStep } from '../../lib/shot/runner.js';
import type { BrowserPages } from '../pageTools.js';
import type { LlmStub } from '../../lib/llmStub.js';

export function makePairSteps(opts: {
  config: CaptureConfig;
  runner: ShotRunner;
  pages: BrowserPages;
  browser: Browser;
  stub: LlmStub;
}): readonly ShotStep[];
