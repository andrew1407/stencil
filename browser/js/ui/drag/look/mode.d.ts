export type DragLook = 'outline' | 'motes' | 'neon';
export declare const LOOK_OUTLINE: 'outline';
export declare const LOOK_MOTES: 'motes';
export declare const LOOK_NEON: 'neon';
/** The class a lit drop target wears for each look (css/animations/icon/drag.css). */
export declare const LOOK_CLASS: Readonly<Record<DragLook, string>>;
/** On the ghost under Neon: its rim glows and pulses in the accent. */
export declare const GHOST_NEON_CLASS: string;
/** The look the motion mode in force gives a drag; any reduced motion reads as the outline. */
export declare function dragLook(): DragLook;
