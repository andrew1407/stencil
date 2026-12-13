import type { Browser, Locator, Page } from 'playwright';
import type { CaptureConfig, ThemeName } from '../lib/captureConfig.js';

export interface ServedPicture { file: string; width: number; height: number; url: string }

export interface BrowserPages {
  /** The cat the run rendered and serves: the subject of every picture shot. */
  picture: ServedPicture;
  /** 'picture' → the served cat's URL; any other key → config.url(key). */
  urlOf(key: string): string;
  fresh(theme: ThemeName): Promise<Page>;
  shared(ctx: { page?: Page }, theme: ThemeName): Promise<Page>;
  blank(page: Page, color?: string): Promise<unknown>;
  loadPicture(page: Page): Promise<void>;
  loadSample(page: Page, name: string): Promise<void>;
  loadTrimmed(page: Page, url?: string): Promise<void>;
  seedProjects(page: Page): Promise<void>;
  projectsPage(ctx: { projects?: Page }, theme: ThemeName): Promise<Page>;
  drawLines(page: Page): Promise<void>;
  openModal(page: Page, key: string, overlay: string): Promise<void>;
  closeModal(page: Page, overlay: string): Promise<void>;
  chatReplied(page: Page): Promise<void>;
  seedLlm(page: Page, baseUrl: string): Promise<unknown>;
  send(page: Page, text: string): Promise<void>;
  gotoApp(page: Page, opts?: object): Promise<Page>;
  settleModalAnimations(page: Page, overlayId: string): Promise<unknown>;
  expectModalOpen(page: Page, overlayId: string): Promise<void>;
  /** One CDP touch point: down, move, up, and a stepped glide. */
  finger(page: Page): Promise<{
    down(x: number, y: number): Promise<unknown>; move(x: number, y: number): Promise<unknown>;
    up(x: number, y: number): Promise<unknown>; glide(x: number, y: number, tx: number, ty: number, steps?: number): Promise<void>;
  }>;
}

export const gotoApp: (page: Page, opts?: object) => Promise<Page>;
export const settleModalAnimations: (page: Page, overlayId: string) => Promise<unknown>;
export const expectModalOpen: (page: Page, overlayId: string) => Promise<void>;
export const freezeMotion: (page: Page) => Promise<void>;
export const seedLlmSettings: (page: Page, baseUrl: string) => Promise<unknown>;
export const sendChat: (page: Page, text: string) => Promise<void>;
export function clearToasts(target: Page | Locator): Promise<void>;

export function makeBrowserPages(opts: { config: CaptureConfig; browser: Browser; mediaUrl: (name: string) => string;
  picture: ServedPicture }): BrowserPages;
