/** The host's assistant as a guest sees it while the host shares its chat: `ok` null until the host says. */
export interface SharedAssistant { host: string; ok: boolean | null; }
/** The host's assistant while its chat shows here, else null. */
export declare const sharedAssistant: () => SharedAssistant | null;
/** The host's assistant shaped as a provider probe for the status dot and its table; null while this editor's own answers. */
export declare const sharedProbe: () => { shared: true; host: string; ok: boolean | null } | null;
/** Sets (or, with null, ends) the host's assistant shown here; every listener hears it. */
export declare const setSharedAssistant: (s: { host?: string; ok?: boolean | null } | null) => void;
/** Listens for the host's assistant changing; returns the unsubscribe. */
export declare const onSharedAssistant: (cb: (s: SharedAssistant | null) => void) => () => void;
/** Why this editor's own assistant settings cannot be opened or changed now ('' when they can). */
export declare const assistantLock: () => string;
/** Why the transcript shown here cannot be cleared now ('' when it can): a sharing host's is the host's to clear. */
export declare const chatClearLock: () => string;
/** A probe of this editor's own assistant, reported for a sharing host to tell its guests. */
export declare const reportOwnProbe: (probe: { ok?: boolean } | null) => void;
/** Listens for this editor's own probe results; returns the unsubscribe. */
export declare const onOwnProbe: (cb: (probe: { ok?: boolean } | null) => void) => () => void;
