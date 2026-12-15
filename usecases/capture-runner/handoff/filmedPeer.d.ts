import type { Browser, Page } from 'playwright';
import type { Cast } from '../lib/shot/cast.js';

export interface FilmedCast { castDir: string; page: Page; cast: { stop(): Promise<Cast> } }
export type FilmedAct = (opts: {
  browser: Browser; dir: string; look: Record<string, any>; timeoutMs: number; casts: FilmedCast[];
}) => Promise<void>;

export const FILMED_ACTS: Readonly<Record<'uiHost' | 'uiGuest', FilmedAct>>;
export function keepCasts(casts: FilmedCast[]): Promise<void>;
