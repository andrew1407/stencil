/** The footer's markup: `v`version, the ecosystem, and the source code link with its copy button. */
export declare const aboutFooterHtml: (version?: string) => string;
/** Copies the repository URL and says so through `say` (the app's notice by default); false when the clipboard refused it. */
export declare const copyRepoLink: (clipboard?: { writeText(text: string): Promise<void> },
  say?: (text: string, kind: string) => void) => Promise<boolean>;
/** Wires the copy button under `root` by delegation; returns the unwiring. */
export declare const wireAboutFooter: (root: EventTarget) => () => void;
