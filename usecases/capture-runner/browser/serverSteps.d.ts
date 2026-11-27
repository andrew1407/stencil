import type { Browser, Page } from 'playwright';
import type { CaptureConfig } from '../lib/captureConfig.js';
import type { Collab } from '../lib/collab.js';
import type { ShotRunner, ShotStep } from '../lib/shot/runner.js';
import type { BrowserPages } from './pageTools.js';

export function makeServerSteps(opts: {
  config: CaptureConfig;
  runner: ShotRunner;
  pages: BrowserPages;
  collab: Collab;
  browser: Browser;
}): readonly ShotStep[];
export function editBothWays(left: Page, right: Page, mark: () => Promise<void>,
  look: { leadMs: number; stepMs: number; holdMs: number; line: number[][]; rect: number[][]; dragSteps: number },
  loadMs: number): Promise<void>;
