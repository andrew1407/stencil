// The toolbar's arrangement: ordered sections of ordered items, either excludable.
export interface ToolbarLayoutItem { id: string; hidden: boolean; }
/** `color`: the title's #rrggbb; absent, the theme's own. */
export interface ToolbarLayoutSection { id: string; title: string; hidden: boolean; items: ToolbarLayoutItem[]; color?: string; }
export interface ToolbarLayout { sections: ToolbarLayoutSection[]; }
export interface ToolbarItemDef { id: string; label: string; icon?: string; text?: string; locked?: boolean; }

export declare const TOOLBAR_LAYOUT_KEY: string;
export declare const TOOLBAR_CANON: {
  newSectionTitle: string; titleMaxLength: number;
  sections: { id: string; title: string; items: ToolbarItemDef[] }[];
};
export declare const toolbarItemDef: (id: string) => ToolbarItemDef | null;
export declare const isLockedItem: (id: string) => boolean;
export declare const defaultToolbarLayout: (known?: Set<string> | null) => ToolbarLayout;
export declare const normalizeToolbarLayout: (saved: unknown, known?: Set<string> | null) => ToolbarLayout;
export declare const sameToolbarLayout: (a: ToolbarLayout, b: ToolbarLayout) => boolean;
export declare const isDefaultToolbarLayout: (layout: unknown, known?: Set<string> | null) => boolean;
/** `sectionId`'s title painted `color`; '' or an unreadable one goes back to the theme's. */
export declare const colorToolbarSection: (layout: ToolbarLayout, sectionId: string, color: string) => ToolbarLayout;
export declare const nextSectionTitle: (taken: Iterable<string>) => string;
export declare const newSectionId: (taken: Iterable<string>) => string;
/** `cb(layout)` after each save; returns the unsubscribe. */
export declare const onToolbarLayout: (cb: (layout: ToolbarLayout) => void) => () => void;
export declare const loadToolbarLayout: (known?: Set<string> | null) => ToolbarLayout;
export declare const saveToolbarLayout: (layout: unknown, known?: Set<string> | null) => ToolbarLayout;
export declare const moveToolbarItem: (layout: ToolbarLayout, itemId: string, toSection: string, index?: number) => ToolbarLayout;
export declare const moveToolbarSection: (layout: ToolbarLayout, sectionId: string, index: number) => ToolbarLayout;
export declare const newToolbarSection: (layout: ToolbarLayout, itemId: string) => ToolbarLayout;
/** Restates the layout to the watchers: another tab's was taken. */
export declare const announceToolbarLayout: (known?: readonly string[] | null) => void;
