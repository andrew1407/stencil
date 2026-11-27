/** Greys both assistant Settings items with why while a paired host's assistant answers here, else frees them. */
export declare const lockAssistantSettings: (doc?: Document) => void;
/** Keeps the Settings items in step with the shared assistant; returns the unsubscribe. */
export declare const wireAssistantLock: (doc?: Document) => () => void;
