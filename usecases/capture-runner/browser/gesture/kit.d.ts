import type { Browser, Page } from 'playwright';
import type { CaptureConfig } from '../../lib/captureConfig.js';
import type { ShotRunner, ShotStep } from '../../lib/shot/runner.js';
import type { BrowserPages } from '../pageTools.js';

export interface XY { x: number; y: number }
export interface DragLook { steps: number; stepMs: number; pauseMs?: number }

export function centre(box: { x: number; y: number; width: number; height: number }): XY;
export function makeGestureKit(opts: { config: CaptureConfig; runner: ShotRunner; browser: Browser; pages: BrowserPages }): {
  drag(page: Page, from: XY, path: XY[], look: DragLook): Promise<void>;
  inView(page: Page, at: [number, number]): XY;
  rest(page: Page): Promise<void>;
  at(page: Page, selector: string): Promise<XY>;
  clip(name: string, drive: (page: Page, look: any) => Promise<void>, prep?: (page: Page, look: any) => Promise<void>): ShotStep;
};
