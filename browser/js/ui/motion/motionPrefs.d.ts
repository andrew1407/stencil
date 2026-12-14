export type MotionMode = 'particles' | 'water' | 'fire' | 'slide' | 'neon' | 'transition' | 'none';
export interface MotionPrefs { mode: MotionMode; drawing: DrawingStyle;
  multiWindow: boolean; hoverPreview: boolean; speed: number; consoleSpeed: number; }

export declare const MOTION_STORAGE_KEY: string;
/** Fired after every change (eventBus/appBus.js EVENTS.motionChanged). */
export declare const MOTION_EVENT: string;
export declare const MOTION_MODES: MotionMode[];
/** The motion modes that paint through cloud.js styleFrame. */
export declare const PARTICLE_MODES: MotionMode[];
export declare const DEFAULT_MOTION_MODE: MotionMode;
export type DrawingStyle = 'particles' | 'neon' | 'transition' | 'none';
export declare const DRAWING_STYLES: DrawingStyle[];
export declare const DRAWING_STYLE_LABELS: [DrawingStyle, string][];
export declare const DEFAULT_DRAWING_ANIMATIONS: DrawingStyle;
/** A stored value as a style: true (the old switch) the default, false 'none', anything unknown the default. */
/** normalizeDrawingStyle, but an unknown word throws (the settings setter's reading). */
export declare const checkedDrawingStyle: (v: unknown) => DrawingStyle;
export declare const normalizeDrawingStyle: (v: unknown) => DrawingStyle;
/** common/config/motion.json `speed`: the Animation speed range, its step and its default. */
export declare const MOTION_SPEED: Readonly<{ min: number; max: number; default: number; step: number }>;
export declare const DEFAULT_MOTION_SPEED: number;
/** Clamped into MOTION_SPEED's range at two decimals; a non-number reads as the default. */
export declare const clampMotionSpeed: (v: unknown) => number;
/** common/config/motion.json `consoleSpeed`: how fast the consoles reveal new output, 1 = at once. */
export declare const CONSOLE_SPEED: Readonly<{ min: number; max: number; default: number; step: number }>;
export declare const DEFAULT_CONSOLE_SPEED: number;
export declare const clampConsoleSpeed: (v: unknown) => number;
export declare const consoleSpeed: () => number;
/** [modeKey, label] pairs for the desktop combo and the extension options page. */
export declare const MOTION_MODE_LABELS: [MotionMode, string][];

/** An unrecognized value falls back to DEFAULT_MOTION_MODE. */
export declare const normalizeMotionMode: (v: unknown) => MotionMode;

/** The prefs in force: the stored ones under any session override. */
export declare const motionPrefs: () => MotionPrefs;
export declare const motionMode: () => MotionMode;
/** The mode a flight's geometry follows: 'slide' under 'neon', else the mode itself. */
export declare const motionFlow: () => MotionMode;
/** Whether the Sliding flights are painted as Neon's beams and frame. */
export declare const neonMotion: () => boolean;
export declare const drawingAnimations: () => DrawingStyle;
/** Many windows open at once, with no backdrop and no outside-click close. Desktop twin: motionPrefs.hpp multiWindow(). */
export declare const multiWindow: () => boolean;
export declare const DEFAULT_MULTI_WINDOW: boolean;
/** Resting on an open selector list's row previews it. Desktop twin: motionPrefs.hpp hoverPreview(). */
export declare const hoverPreview: () => boolean;
export declare const DEFAULT_HOVER_PREVIEW: boolean;
/** True while a session override lies over the stored prefs. */
export declare const motionOverridden: () => boolean;
export declare const motionSpeed: () => number;
/** DEFAULT_MOTION_SPEED / speed: the factor every interface duration is stretched by, exactly 1 at the default. */
export declare const motionScale: () => number;
/** `ms` stretched by motionScale(), rounded; returned untouched at the default. */
export declare const motionMs: (ms: number) => number;
/** A clock for one flight, started now, whose ms pass at the speed in force at its start. */
export declare const motionClock: (real?: () => number) => () => number;
export declare const storedMotionMode: () => MotionMode;
export declare const showMotionStyle: () => string;
/** Whether a logo show may fly a cloud: false in 'slide', 'transition' and 'none'. */
export declare const showDustAllowed: () => boolean;
/** Reads prefers-reduced-motion live, at call time. */
export declare const prefersReducedMotion: () => boolean;
/** True when mode is 'none' or the OS prefers reduced motion. */
export declare const motionReduced: () => boolean;
/** False in 'slide'/'transition'/'none': the surface's own CSS entrance is in charge instead. */
export declare const dustEnabled: () => boolean;
/** 'dust' | 'water' | 'fire', or null when no particles fly. */
export declare const particleStyle: () => string | null;
export declare const drawMotionEnabled: () => boolean;
/** The style a stroke flies in now: 'none' while nothing may move. */
export declare const drawingStyle: () => DrawingStyle;
/** Mirrors what prePaintTheme.js writes before first paint (data-motion on <html>). */
export declare const applyMotionAttr: (root?: Element | null) => void;
/** Persist, restamp <html>, publish MOTION_EVENT; a user's choice ends any override. */
export declare const setMotionPrefs: (patch?: Partial<MotionPrefs>) => MotionPrefs;
/** Wear the prefs another tab stored, writing nothing back; ends any session override. */
export declare const adoptStoredMotionPrefs: () => MotionPrefs;
/** A session-only layer over the stored prefs (null lifts it); the store is never written. */
export declare const setMotionOverride: (patch: Partial<MotionPrefs> | null) => MotionPrefs;
/** Tests only: forget what was loaded and read the store again. */
export declare const reloadMotionPrefs: () => MotionPrefs;
