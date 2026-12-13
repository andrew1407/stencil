// Shapes for llm/replyImages.js — the §6.6 reply pictures each wire carries, checked against
// providers.json → replyImages. Byte-pinned with browser-extension/src/llm/replyImages.d.ts.
import type { ChatImage } from './client.js';

export declare const REPLY_IMAGES: Readonly<{ maxCount: number; maxBytes: number; maxSide: number; maxPixels: number; mediaTypes: string[]; note: string }>;
/** The allowed type the payload's leading bytes name, or ''. */
export declare const sniffReplyImage: (b64: string) => string;
export declare const replyImageOf: (declared: string | null | undefined, data: unknown) => ChatImage | null;
/** Only a data: URL yields an image; any other URL is never fetched. */
export declare const replyImageOfUrl: (url: unknown) => ChatImage | null;
export declare const keepReplyImages: (candidates: Array<ChatImage | null>) => { images: ChatImage[]; dropped: number };
export declare const REPLY_IMAGE_PARTS: Readonly<Record<'ollama' | 'openai' | 'server' | 'anthropic', (reply: unknown) => Array<ChatImage | null>>>;
/** openai-compat content as text, or null when it is neither a string nor a parts array. */
export declare const openaiText: (content: unknown) => string | null;
/** True for a clip type (GIF, MP4, WebM — llm-chat §14.6) rather than a still picture. */
export declare const isClipType: (mediaType: string) => boolean;
/** True when a decoded width x height is past maxSide on a side or past maxPixels in all. */
export declare const pastReplyImageSize: (width: number, height: number, maxSide?: number) => boolean;
