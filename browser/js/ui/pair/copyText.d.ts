/** Copies to the clipboard; on refusal shows `el` so the user can copy it by hand. */
export declare const copyCode: (text: string, el?: HTMLTextAreaElement | null) => Promise<boolean>;
/** The clipboard's text into `field`, as typing would; '' once pasted, else why not. */
export declare const pasteText: (field: HTMLInputElement | null) => Promise<string>;
