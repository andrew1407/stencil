import type { Browser } from 'playwright';
import type { CaptureConfig } from '../../lib/captureConfig.js';
import type { ShotRunner, ShotStep } from '../../lib/shot/runner.js';

export function makeLinkPreviewSteps(opts: {
  config: CaptureConfig; runner: ShotRunner; browser: Browser; appUrl: string;
}): readonly ShotStep[];
