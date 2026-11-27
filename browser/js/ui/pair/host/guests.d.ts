// The Host tab's connected guests, each with its code and a disconnect button.
import type { PairController } from '../../../net/pair/controller.js';

export declare const wireGuests: (ctl: PairController, byId: (id: string) => HTMLElement, tabNames?: Map<string, string>) => {
  render(state?: PairController['state'], animate?: boolean): void;
  /** The next opening starts folded. */
  reset(): void;
};
