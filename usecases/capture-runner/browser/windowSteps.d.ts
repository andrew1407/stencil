import type { Browser } from 'playwright';
import type { CaptureConfig } from '../lib/captureConfig.js';
import type { ShotRunner, ShotStep } from '../lib/shot/runner.js';
import type { LlmStub } from '../lib/llmStub.js';
import type { BrowserPages } from './pageTools.js';

/** The console, the top menu editor (still and clip) and a reply's picture and clip in the chat; `clipFile` is the sample MP4. */
export function makeWindowSteps(opts: {
  config: CaptureConfig; runner: ShotRunner; pages: BrowserPages; browser: Browser; stub: LlmStub; clipFile: string;
}): readonly ShotStep[];
