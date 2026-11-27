/** Copies the repository URL; `btn` reads "Copied" for a moment. False when the clipboard refused it. */
export declare const copyRepoLink: (btn: HTMLElement, clipboard?: { writeText(text: string): Promise<void> }) => Promise<boolean>;
/** The footer element: `v<version>` (nothing for an empty version), the ecosystem, and the source code link with its copy button. */
export declare const aboutFooter: (doc: Document, version: string) => HTMLElement;
/** Puts the footer under the last card; `version` defaults to the manifest's. */
export declare const installAboutFooter: (doc?: Document, version?: string) => HTMLElement;
