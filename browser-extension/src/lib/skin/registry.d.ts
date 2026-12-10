// Every session skin this extension wears, by name (browser twin: js/ui/logo/stageTrigger.js SKIN_SESSIONS).

/** One skin's page-wide facts: its favicon as an SVG document in `hex` (`dark`: the page's face), and its off notice. */
export interface SessionSkinEntry {
  favicon(hex: string, dark: boolean): string;
  offToast: string;
}
/** The skins by the name `<html data-skin>` carries. */
export declare const SESSION_SKINS: Readonly<Record<string, SessionSkinEntry>>;
