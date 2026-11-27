/** One of a shared-chat entry's pictures (contracts/pair §6c). */
export interface PairChatImageRef { id: string; type: string; }
/** One shared-chat entry as a guest shows it (contracts/pair §6c). */
export interface PairChatEntry { id: number; role: 'user' | 'assistant'; text: string; by: string; pending: boolean; images: PairChatImageRef[]; }
export declare const isChatImageId: (id: unknown) => boolean;
export declare const isChatImageType: (t: unknown) => boolean;
/** Whether `bytes` start with `type`'s signature (PNG, JPEG, WebP). */
export declare const signatureOk: (type: string, bytes: Uint8Array) => boolean;
/** The size a picture's header declares (PNG IHDR, a JPEG frame header, WebP VP8/VP8L/VP8X), or null. */
export declare const pictureSize: (type: string, bytes: Uint8Array) => { w: number; h: number } | null;
/** Its signature, and a declared size within `caps.maxChatImageSide` and `caps.maxChatImagePixels` (§6c). */
export declare const pictureOk: (type: string, bytes: Uint8Array, caps?: { maxChatImageSide: number; maxChatImagePixels: number }) => boolean;
export declare const bytesToBase64: (bytes: Uint8Array) => string;
/** Null for anything but padded standard base64, or past `maxBytes` decoded. */
export declare const base64ToBytes: (data: unknown, maxBytes?: number) => Uint8Array | null;
/** A guest's posted `images` decoded, or null when any breaks §6c's picture rules; absent is none. */
export declare const chatImagesOf: (images: unknown, caps?: { maxChatImages: number; maxChatImageBytes: number; maxChatImageSide?: number; maxChatImagePixels?: number }) => Array<{ type: string; bytes: Uint8Array }> | null;
/** One of an entry's pictures (§6c): the id a guest reads it by, and its type. */
export interface ChatImageRef { id: string; type: string; }
/** One shared-chat entry on the wire (§6c): its words and its pictures, capped. */
export interface ChatEntryWire { type: 'chatEntry'; id: number; role: 'user' | 'assistant'; text: string; by: string; pending: boolean; images: ChatImageRef[]; }
/** A shared-chat entry as the host's app hands it over. */
export interface ChatEntryIn { id: number; role: string; text: string; by?: string; pending?: boolean; images?: ChatImageRef[]; }
/** The entry as the host sends it. */
export declare const chatEntryOf: (e: ChatEntryIn) => ChatEntryWire;
/** `{ on }` for a chat event, `{ ready }` for the host's assistant status, `{ entry }` for a valid entry, else null. */
export declare const chatEventOf: (e: unknown) => { on: boolean } | { ready: boolean } | { entry: PairChatEntry } | null;
