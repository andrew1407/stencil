// The viewer lock (pair contract §6b): one predicate, one reason.
import type { DrawingApp } from '../drawingApp.js';

type Link = { address?: string } | null | undefined;

export declare const VIEW_ONLY: string;
/** True while a viewer guest's `link` (the open project's by default) is its host's. */
export declare const viewerLocked: (app: DrawingApp, link?: Link) => boolean;
/** `viewerLocked`, toasting the reason once when it holds. */
export declare const viewerRefuses: (app: DrawingApp, link?: Link) => boolean;
/** True when an editing gesture stops: a viewer told why (viewerRefuses), or a comparison view. */
export declare const refusesEdit: (app: DrawingApp) => boolean;
/** `!refusesEdit` without the toast: neither a viewer guest nor a comparison view. */
export declare const canEdit: (app: DrawingApp) => boolean;
/** Throws `stencil: <VIEW_ONLY>` when `viewerLocked`. */
export declare const assertEditable: (app: DrawingApp, link?: Link) => void;
/** True while this tab is a viewer guest: nothing it sends may write to its host. */
export declare const hostReadOnly: (app: DrawingApp) => boolean;
/** Throws `stencil: <VIEW_ONLY>` when `address` is a viewer guest's host. */
export declare const assertHostWritable: (app: DrawingApp, address: string | null | undefined) => void;
