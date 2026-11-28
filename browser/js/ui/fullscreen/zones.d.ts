import type { FsPanel, FsPanels } from './panels.js';

/** Wires the edge bands, the strip, the list, its resizer and the chat into their reveal groups; returns the chat's own reveal and a dispose that removes every listener and the chat's observer. */
export declare const wireFsZones: (deps: {
  el: (id: string) => HTMLElement | null;
  panels: FsPanels;
  chat: HTMLElement | null;
  dust?: (...args: never[]) => unknown;
}) => { chat: FsPanel | null; dispose: () => void };
