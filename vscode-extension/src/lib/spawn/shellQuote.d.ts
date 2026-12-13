// Shape of shellQuote.js — the per-shell quoting rules a command line is composed with.
export interface ShellRules {
  safe: RegExp; cd: string; lead: string; quote: (text: string) => string;
}
export declare const DEFAULT_KIND: string;
export declare const SAFE_POSIX: RegExp;
export declare const SAFE_CMD: RegExp;
export declare const SAFE_FISH: RegExp;
export declare const SAFE_PS: RegExp;
/** Matches a character a terminal would act on instead of typing, whatever the quoting. */
export declare const UNTYPEABLE: RegExp;
export declare const SHELLS: Record<string, ShellRules>;
export declare const shellKind: (shell?: string) => string;
export declare const shellFor: (kind?: string) => ShellRules;
