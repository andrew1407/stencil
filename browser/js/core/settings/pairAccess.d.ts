// What a new pairing guest may do until its host says otherwise, from Visuals & settings.
export declare const PAIR_ACCESS_KEY: string;
/** True for a word pair.json's access levels name. */
export declare const isAccess: (a: unknown) => a is 'edit' | 'view';
/** 'view' unless the user chose 'edit' (in any tab of this browser: read at each call). */
export declare const newGuestAccess: () => 'edit' | 'view';
/** `cb(access)` after each change; returns the unsubscribe. */
export declare const onNewGuestAccess: (cb: (access: 'edit' | 'view') => void) => () => void;
/** Stores and returns it; an unknown word stores the default ('view'). */
export declare const setNewGuestAccess: (v: unknown) => 'edit' | 'view';
export declare const reloadNewGuestAccess: () => 'edit' | 'view';
