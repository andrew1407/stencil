// Plain text to the clipboard from any page: the async API, else the older copy command.
/** Copies `text`; false when both the clipboard API and the copy command refused. `doc`/`nav` default to the page's. */
export declare const copyText: (text: string, env?: { doc?: Document | null; nav?: { clipboard?: { writeText?(text: string): Promise<void> } } | null }) => Promise<boolean>;
