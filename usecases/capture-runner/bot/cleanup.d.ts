import type { Page } from 'playwright';
export function cleanUp(page: Page, chat: { send(text: string): Promise<unknown> },
  opts: { ownBot: boolean; keepChat: boolean; waits: { menuMs: number } }): Promise<void>;
