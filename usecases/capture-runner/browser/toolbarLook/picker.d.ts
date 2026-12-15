import type { Page } from 'playwright';

/** Chrome's colour picker drawn under `anchor`, each of `colors` dragged in by the real mouse, then closed. */
export function pickColors(page: Page, anchor: { x: number; y: number; width: number; height: number }, colors: string[], look: { moveSteps: number; stepMs: number }): Promise<void>;
