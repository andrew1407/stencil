// A saved project row's host entries while this tab is a guest.
export interface MenuItem { icon: string; label: string; onClick: (at?: unknown) => unknown; }
/** Save, Move or Copy to the host for a local row; Make a local copy for one of the host's; none unpaired. */
export declare const hostRowItems: (deps: {
  app: unknown; meta: { id: string | number; name?: string; address?: string; remoteId?: string | number | null };
  serverLinked: boolean; render: () => void; scrollRowIntoView: (id: unknown) => void;
  menuBtn: Element | null; openElsewhere: () => boolean;
}) => MenuItem[];
