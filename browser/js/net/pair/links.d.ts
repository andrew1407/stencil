// A guest's local projects that stand for its host's, in memory for the pairing's life.
import type { PairSession } from './session.js';

export interface PairLinkRef { address: string; remoteId: string; version: number; }
/** What a guest is told where only the host may replace or remove. */
export declare const HOST_OWNS: string;
/** A guest's stand-in for its host's project, or the host's project its editor shows (`active`): only the host removes it. */
export declare const hostOwned: (app: { pairing?: unknown; remoteLink?: { address?: string } | null }, id: string | number | null, active: boolean) => boolean;
export declare class PairLinks {
  constructor(session: () => PairSession | null);
  /** `localId` now stands for the host's `link.remoteId`; links to anything but the joined host are ignored. */
  note(localId: string | number | null, link: { address: string; remoteId: string | number } | null, opts?: { own?: boolean }): void;
  /** The guest's own project it saved to the host: it outlives the pairing. */
  forget(localId: string | number | null): void;
  /** As guest: the host stopped sharing `remoteId`; true when `address` is a pairing's (handled here). */
  gone(app: object, address: string | undefined, remoteId: string): boolean;
  isOwn(localId: string | number | null): boolean;
  /** A local id standing for one of the live host's projects, not the guest's own. */
  hosts(localId: string | number | null): boolean;
  /** Local ids that only stood for the host's projects (contract §7). */
  standIns(): (string | number)[];
  linkOf(localId: string | number): PairLinkRef | null;
  /** The local id as the store keeps it. */
  localOf(address: string, remoteId: string | number): string | number | null;
  /** The meta as the list shows it: carrying its host link while the pairing lasts. */
  withLink<T extends { id: string | number; address?: string | null }>(meta: T): T;
  clear(): void;
}
