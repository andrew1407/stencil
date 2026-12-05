// Shapes for lib/pageKit/inject.js — injecting a page script as the kit, its entry and a call.

/** The kit's path in the extension package. */
export declare const PAGE_KIT_FILE: string;
/** The kit followed by each named entry under src/content/pageKit/. */
export declare const kitFiles: (...entries: string[]) => string[];
/** Loads `files` (default: the kit alone) into the call's target and world, then runs the call. */
export declare const executeWithKit: (call: { files?: string[]; target: object; world?: string; func: (...args: any[]) => unknown; args?: unknown[] }) => Promise<Array<{ result?: unknown; frameId?: number }>>;
