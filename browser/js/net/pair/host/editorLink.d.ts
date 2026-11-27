// The host's own editor linked to its responder while it shows a shared project (contracts/pair §1).
import type { PairSession } from '../session.js';

export declare class EditorLink {
  constructor(app: unknown, session: () => PairSession | null);
  /** Links the editor to the responder when `id` is shared; any other project keeps its link. */
  relink(id: string | number | null): void;
  /** The editor opened `id`: the link it had is forgotten, then `relink(id)`. */
  opened(id: string | number | null): void;
  /** Puts back the link the editor had before `relink`; nothing when it was never relinked. */
  unlink(): void;
}
