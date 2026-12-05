// Shapes for background/senderTrust.js — the sender class each worker-bound message needs.

export type SenderClass = 'extension' | 'editor' | 'page';

/** Keyed by `MSG` channel name; a channel not listed is refused. */
export declare const SENDER_CLASS: Readonly<Record<string, SenderClass>>;

/** Whether `sender` may send `type`; 'editor' channels are judged again by `privileged`. */
export declare function senderAdmitted(type: string, sender?: { url?: string; tab?: { id?: number; url?: string } }): boolean;
