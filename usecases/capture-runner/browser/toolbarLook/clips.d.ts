import type { Browser } from 'playwright';
import type { CaptureConfig } from '../../lib/captureConfig.js';
import type { ShotRunner, ShotStep } from '../../lib/shot/runner.js';
import type { BrowserPages } from '../pageTools.js';

/** The top menu editor's clips: reorder, title colours, left out and brought back, sections emptied away and Reset All. */
export function makeToolbarLookClips(opts: {
  config: CaptureConfig; runner: ShotRunner; pages: BrowserPages; browser: Browser;
}): readonly ShotStep[];
