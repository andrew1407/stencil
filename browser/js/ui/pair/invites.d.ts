import type { PairController } from '../../net/pair/controller.js';
/** Why New invite rests while an invite is open. */
export declare const FINISH_FIRST: string;
/** The Host tab's invite cards inside `list`; `changed` re-renders the tab when one comes or goes. */
export declare const wireInvites: (ctl: PairController, list: HTMLElement, changed: () => void) => {
  /** Makes an invite, adds its card, copies its code. */
  add(): Promise<void>;
  /** Clears the cards when not hosting; shows the empty line when there are none. `animate` plays them leaving. */
  render(hosting: boolean, animate?: boolean): void;
  /** An invite is being made or waits for its guest: the next one waits for it. */
  readonly open: boolean;
  /** A waiting card whose Viewer / Editor the user left alone takes the default in force. */
  followDefault(): void;
  /** Cancels every open invite. */
  reset(): void;
};
