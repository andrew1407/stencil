// The debounced commit a burst collapses into, landed by undo, redo and a project switch.
import type { DrawingApp } from '../drawingApp.js';

/** `commit` once `key`'s burst has been quiet for DEBOUNCE.editCommitMs; dropped if the picture or project changed. */
export declare const commitLater: (app: DrawingApp, key: string, commit: () => void) => void;
/** Runs every pending commit now. */
export declare const flushCommits: (app: DrawingApp) => void;
/** Cancels every pending commit, superseded by a step just pushed. */
export declare const dropCommits: (app: DrawingApp) => void;
/** How many commits wait. */
export declare const pendingCommits: (app: DrawingApp) => number;
