// The paired host as a place to keep work: picker labels, a guest's new-image question, ownership.
import type { PairState } from '../../../net/pair/controller.js';

/** The pairing this tab joined as a guest, or null. */
export declare const joinedHost: (app: unknown) => PairState | null;
/** The editor shows one of the host's projects. */
export declare const hostOwns: (app: unknown) => boolean;
export declare const isHostAddress: (app: unknown, url: string | null | undefined) => boolean;
/** Real servers only: a pairing's address is never one. */
export declare const serverUrls: (app: unknown) => string[];
/** The servers, and the host while this tab is its guest. */
export declare const targetUrls: (app: unknown) => string[];
export declare const targetLabel: (app: unknown, url: string) => string;
/** Where a new image goes (a guest is asked); undefined when the user backed out; `fresh` when the editor was cleared for a project of its own. */
export declare const placeNewImage: (app: unknown, opts?: { address?: string | null; answered?: boolean; confirmReplace?: (() => Promise<boolean>) | null }) => Promise<{ address: string | null; fresh: boolean } | undefined>;
/** A pasted picture: placed for a guest, else over the open project once `confirmReplace` agrees; false when backed out. */
export declare const pasteOver: (app: unknown, file: File, confirmReplace: () => Promise<boolean>) => Promise<boolean>;
/** fillTargetSelect's choices: the targets, named, a guest's starting on its host. */
export declare const pickerOf: (app: unknown) => { urls: string[]; label: (url: string) => string; pick: string };
/** Where a linked project's other copy stays: `on the server <address>`, or `with the paired host` (its address is never shown). */
export declare const staysWhere: (address: string) => string;
/** A row badge for a paired host's project: `Host · name` while joined, else `Paired host`. */
export declare const hostBadgeLabel: (app: unknown, url: string) => string;
