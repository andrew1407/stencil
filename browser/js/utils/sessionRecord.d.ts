// One record held in this tab's sessionStorage until its `expiresAt`.
export declare const tabStorage: () => Storage | null;
export interface SessionRecord<T> {
  /** The held record, or null; an expired, malformed or invalid one is dropped on the way. */
  read(now?: number): (T & { expiresAt: number }) | null;
  /** Holds `fields` for the TTL from `now`; the expiry, or 0 when not held. */
  write(fields: T, now?: number): number;
  forget(): void;
}
export declare const sessionRecord: <T extends object>(item: string, ttlMs: number, valid: (rec: Record<string, unknown>) => boolean) => SessionRecord<T>;
