import type { ExtensionContext } from 'vscode';
/** `Stencil for VS Code v<version> · <ecosystem> · <repository>`, the version left out when it is empty. */
export declare const aboutText: (version: string) => string;
/** Shows the about message; its button opens the repository. Resolves to the button picked, if any. */
export declare const showAbout: (version: string) => Promise<string | undefined>;
export declare const register: (context: ExtensionContext) => void;
