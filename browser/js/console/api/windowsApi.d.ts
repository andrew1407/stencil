import type { ApiPart, ConsoleUi } from '../apiPart.js';
export interface WindowSpec {
  key: string;
  title: string;
  overlay: string;
  opener: string | string[];
  hotkey?: string;
  aliases?: string[];
}
export declare const WINDOWS: readonly WindowSpec[];
export declare const createWindowsApi: (deps?: { ui?: Partial<ConsoleUi> }) => ApiPart;
