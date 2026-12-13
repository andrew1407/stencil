// Classic script (see lib/accent/accent.js): no ES exports — publishes window.StencilSkinSheets on a page whose
// tag carries data-skin-sheets. Browser twin: js/ui/skin/load.js.

/** A skin's sheets and painters, fetched on its first wear. */
export interface StencilSkinSheets {
  /** Each skin's sheet names, lib/<skin>/<name>.css in cascade order, space-separated. */
  sheets: Readonly<Record<string, string>>;
  /** Fetches a skin's painters (lib/skin/install.js sets it); null before the page's modules run. */
  prepare: ((name: string) => Promise<unknown>) | null;
  /** True once the skin's sheets (and painters, where `prepare` was set) are in. */
  ready(name: string): boolean;
  /** Links the skin's sheets after the page's own and fetches its painters; one fetch per skin. */
  wear(name: string, block?: boolean): Promise<void>;
}
