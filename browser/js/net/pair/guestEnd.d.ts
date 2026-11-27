// What a guest drops once its pairing ends (contract §7).
import type { PairLinks } from './links.js';

/** The host stopped sharing `remoteId`: its stand-in goes, an editor on it clears unless the project is the guest's own. */
export declare const dropHostProject: (app: object, links: PairLinks, address: string | undefined, remoteId: string) => boolean;
/** Clears an editor on the host's work and deletes every stand-in project; the guest's own stay. */
export declare const dropStandIns: (app: object, links: PairLinks) => void;
/** A follow's open that landed after its pairing ended: the project it made goes, the editor clears. */
export declare const dropLateStandIn: (app: unknown, address: string) => void;
