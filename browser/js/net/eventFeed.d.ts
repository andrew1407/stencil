// One connection's live /ws events feed, redialled after an unexpected drop.
export interface EventFeedHooks {
  /** The feed's ws URL. */
  url(): string;
  /** The first message the socket sends once open. */
  hello(): object;
  /** A project event, or `{ type: 'feed-resumed' }` once a redial's socket opens. */
  event(msg: { type: string; [k: string]: unknown }): void;
  /** The feed dropped while the connection still wanted it. */
  lost(): void;
  /** A redial's re-run; it opens the feed again once it holds. */
  handshake(): Promise<unknown>;
}
export declare class EventFeed {
  constructor(WS: (new (url: string) => WebSocket) | undefined, hooks: EventFeedHooks);
  open(): void;
  /** For good: no redial, no reopen. */
  close(): void;
}
