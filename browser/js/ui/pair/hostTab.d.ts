import type { PairController, PairState } from '../../net/pair/controller.js';
export declare const wireHostTab: (app: unknown, ctl: PairController, byId: (id: string) => HTMLElement, tabNames?: Map<string, string>) => {
  /** `animate` (default true) plays rows coming and going; false while the window opens. */
  render(s?: PairState, animate?: boolean): void; refreshTabs(): Promise<void>; reset(): void;
  /** Every Viewer / Editor the user left alone (tab rows, waiting invite cards) takes the default in force. */
  followDefault(): void;
};
