import type { FloatRect } from './dock.js';

export declare const DOCKS: string[];
export declare const FLOAT_DEFAULT: FloatRect;
export declare const DRAG_THRESHOLD_PX: number;
export declare const DOCK_MIN_SIZE: number;
export declare const DOCK_MAX_FRACTION: number;
export declare const FLOAT_MIN_W: number;
export declare const FLOAT_MIN_H: number;
export declare const COMPACT_CHAT_W: number;
export declare const COMPACT_CHAT_H: number;
export declare const DOCK_ZONE_BAND: number;

export declare const clampFloatRect: (r: Partial<FloatRect> | null | undefined, vw: number, vh: number) => FloatRect;

/** The compact popover shape the toolbar icon's gestures open, anchored to it. */
export declare const compactChatRect: (anchor: Element, vw: number, vh: number) => FloatRect;

/** Resize by dragging edge/corner `dir` ('n'|'s'|'e'|'w'|'ne'|'nw'|'se'|'sw'); the opposite edge stays anchored. */
export declare const resizeFloatRect: (r: FloatRect, dir: string, dx: number, dy: number, vw: number, vh: number) => FloatRect;

/** The float rect moved so its top-left corner sits on (x, y), kept inside the viewport. */
export declare const floatRectAt: (r: Partial<FloatRect> | null | undefined, x: number, y: number, vw: number, vh: number) => FloatRect;

/** The edges a panel docks to, in the order the drop zones are tested and laid down. */
export declare const DOCK_SIDES: readonly ('left' | 'right' | 'top' | 'bottom')[];

/** The edge a chat drag arms: every band the window overlaps (null = the cursor point alone), nearest the cursor. */
export declare const dockZoneFor: (win: { x: number; y: number; w: number; h: number } | null, x: number, y: number, vw: number, vh: number, band?: number) => string | null;
/** Which edge drop zone a point falls in during an icon drag; corners take the nearest edge. */
export declare const dockZoneAt: (x: number, y: number, vw: number, vh: number, band?: number) => string | null;

export interface GearProbe {
  provider?: string;
  url?: string;
  model?: string;
  /** null while a paired host has not yet said whether its assistant answers. */
  ok: boolean | null;
  detail?: string;
  /** Set while a paired host's assistant answers here (contracts/pair §6c), with that host's name. */
  shared?: boolean;
  host?: string;
}

export interface GearStatusRow { label: string; value: string; state?: string; }

export declare const gearStatusRows: (probe: GearProbe | null | undefined) => GearStatusRow[];
export declare const gearTipFootText: (probe: GearProbe | null | undefined) => string;
/** The tooltip's facts in one line for the "…" menu on a touch screen; `note` is why Settings is greyed while shared. */
export declare const statusLine: (probe: GearProbe | null | undefined) => { text: string; state: 'ok' | 'error' | 'connecting'; note: string };
/** 'top' for a window narrower than it is tall, else 'left': where the chat opens until the user places it. */
export declare const openingDock: (w?: number, h?: number) => 'top' | 'left';
