import type { FsPanel, FsPanels } from './panels.js';

/** Wires the edge bands, the strip, the list, its resizer and the chat into their reveal groups; returns the chat's own reveal and a dispose that removes every listener and the chat's observer. */
export declare const wireFsZones: (deps: {
  el: (id: string) => HTMLElement | null;
  panels: FsPanels;
  chat: HTMLElement | null;
  dust?: (...args: never[]) => unknown;
}) => { chat: FsPanel | null; dispose: () => void };

/** The composer hotkey's way in: an open, unpinned fullscreen chat that is away comes in from its edge and its composer takes focus; false when the chat is not away (the press is the plain toggle's). */
export declare const revealAwayChat: () => boolean;
