// The shared chat's pictures as the app holds them (contracts/pair §6c): host registration, guest reads, guest sends.
import type { PeerAttachment } from './controller.js';

export declare const GONE_PICTURE: string;
export declare const UNREAD_PICTURE: string;
export declare const dataUrlOf: (type: string, bytes: Uint8Array) => string;
/** As host: each row's pictures registered once by `register(type, bytes | null)`; a re-send reuses their ids. */
export declare const hostPictures: (register: (type: string, bytes: Uint8Array | null) => string) => {
  of(row: { id: number; role: string; attachments?: Array<{ dataUrl?: string }>; results?: Array<{ dataUrl?: string }> }): Array<{ id: string; type: string }>;
  prune(rows: ReadonlyArray<{ id: number }>): void;
  clear(): void;
};
/** A guest's posted pictures as its turn's attachments: header-checked, downscaled, a thumbnail for its row; undecodable ones dropped. */
export declare const peerAttachments: (images?: Array<{ type: string; bytes: Uint8Array }>,
  downscale?: (blob: Blob) => Promise<string>, thumb?: (dataUrl: string) => Promise<string>) => Promise<PeerAttachment[]>;
export type GuestPicture = { dataUrl: string } | { gone: string };
/** As guest: each picture read once through `fetchPicture`, as a data: URL or why it could not be; past `budget`
 *  bytes (caps.maxChatImageStore) the oldest go, each told to `dropped`. */
export declare const guestPictures: (fetchPicture: (id: string) => Promise<Blob>, opts?: { budget?: number; dropped?: (id: string) => void }) => {
  read(ref: { id: string; type: string }): Promise<GuestPicture>;
  forget(ids: Iterable<string>): void;
  clear(): void;
  readonly size: number;
  /** The bytes held now. */
  readonly bytes: number;
};
/** The row fields an entry's pictures fill: a user row's attachments, an assistant row's results. */
export declare const rowPictures: (role: string, pics: GuestPicture[]) =>
  { attachments: Array<{ name: string; kind: 'image'; dataUrl: string; gone?: true }> } | { results: Array<{ label: string; dataUrl: string; gone?: true }> };
/** A guest's staged attachments as `POST /pair/chat` `images`, or why they cannot go. */
export declare const outgoingPictures: (attachments?: ReadonlyArray<{ name?: string; kind?: string; dataUrl?: string }>) => { images: Array<{ type: string; data: string }> } | { error: string };
