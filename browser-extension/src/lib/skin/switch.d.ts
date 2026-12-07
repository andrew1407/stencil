// A session skin's switch over window.StencilSkin (browser twin: js/ui/logo/stageTrigger.js SKIN).
/** The skin `<html data-skin>` carries, or null. */
export declare const skinOn: (doc?: Document) => 'webcore' | 'aqua' | 'retrowave' | 'vice' | 'destiny' | 'creed' | null;
/** True for a skin this page has a switch for (every skin of stageRules.js SKINS). */
export declare const hasSkinSwitch: (name: string) => boolean;
/** Flips `name` through the facade; the state it is left in, false without the facade. */
export declare const toggleSkin: (name: string, win?: Window & typeof globalThis) => boolean;
