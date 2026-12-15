import type { Locator, Page } from 'playwright';
import type { CaptureConfig } from '../../lib/captureConfig.js';
import type { BrowserPages } from '../pageTools.js';

export function item(page: Page, id: string): Locator;
export function section(page: Page, id: string): Locator;

interface Pace { moveSteps: number; stepMs: number; holdMs: number; restAt: [number, number] }
type Point = { x: number; y: number };

/** The top menu editor opened, worked by the real mouse, and saved onto the toolbar. */
export function makeBoard(opts: { config: CaptureConfig; pages: BrowserPages }): {
  openEditor(page: Page): Promise<void>;
  drag(page: Page, grip: Locator | Point, to: Locator, look: Pace): Promise<void>;
  corner(page: Page, sectionId: string): Promise<Point>;
  click(page: Page, target: Locator, look: Pace): Promise<void>;
  tryColors(page: Page, sectionId: string, colors: string[], look: Pace): Promise<void>;
  saveAndShow(page: Page, look: Pace): Promise<void>;
};
