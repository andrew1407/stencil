import type { Browser, Page } from 'playwright';
import type { CaptureConfig } from '../../lib/captureConfig.js';
import type { ShotRunner, ShotStep } from '../../lib/shot/runner.js';
import type { BrowserPages } from '../pageTools.js';

export function pairConnectStep(opts: {
  config: CaptureConfig; browser: Browser; runner: ShotRunner; pages: BrowserPages;
  themed: (page: Page, theme: string) => Promise<void>;
}): ShotStep;
