// The same-browser relay for pairing codes between tabs of one origin.

/** `signal` aborts when the inviting tab withdraws the offer. */
export interface TabOffer { from: string; name: string; code: string; signal: AbortSignal; reply(answerCode: string): void; /** `busy`: this tab is already pairing. */ decline(busy?: boolean): void; }
/** "Tab · <image name>", or "Tab with no image". */
export declare function tabLabel(imageName?: string): string;
export declare class TabRelay {
  constructor(opts?: { BroadcastChannelImpl?: typeof BroadcastChannel; name?: () => string });
  readonly id: string;
  /** This tab's name as its sibling tabs list it. */
  name: () => string;
  readonly available: boolean;
  onOffer(cb: (offer: TabOffer) => void): () => void;
  discover(ms?: number): Promise<{ id: string; name: string }[]>;
  /** The other tab's answer code; rejects with code 'refused' when it declines, 'busy' when it is already pairing. */
  invite(to: string, offer: { code: string; name?: string }, timeoutMs?: number): Promise<string>;
  /** Takes back the invite waiting on `to`: its invite() rejects with code 'cancelled'. */
  withdraw(to: string): void;
  close(): void;
}
