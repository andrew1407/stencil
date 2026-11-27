// The copy/paste signaling codes (contracts/pair/pair-contract.md §8).

export type CodeKind = 'offer' | 'answer';
export interface OfferPayload { sdp: string; secret: string; name: string; }
export interface AnswerPayload { sdp: string; name: string; }
/** `reason`: prefix · base64 · truncated · tooLong · tooLarge · length · inflate · json · sdp · secret. */
export declare class CodeError extends Error { constructor(reason: string, message?: string); reason: string; }
export declare const toBase64Url: (bytes: Uint8Array) => string;
/** Null for text that is not unpadded base64url. */
export declare const fromBase64Url: (s: string) => Uint8Array | null;
export declare const newSecret: () => string;
export declare const encodeCode: (kind: CodeKind, payload: OfferPayload | AnswerPayload) => Promise<string>;
export declare const decodeCode: (kind: CodeKind, text: string) => Promise<OfferPayload | AnswerPayload>;
/** '' when the text carries neither prefix. */
export declare const codeKind: (text: string) => CodeKind | '';
