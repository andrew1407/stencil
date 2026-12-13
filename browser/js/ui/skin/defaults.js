// The defaults a reset returns to: under a skin, the look its word sets (webcore: still, no line drawing,
// Gray; aqua: Sliding, Transition line drawing, Blue; each its face), else the app's own (System). Read when the reset lands, so the skin on then decides.
// Desktop twin: support/skin/skinDefaults.hpp.
import { DEFAULT_ACCENT } from '../../core/settings/accents.js';
import { DEFAULT_MOTION_MODE, DEFAULT_DRAWING_ANIMATIONS } from '../motion/motionPrefs.js';
import { activeLook } from './session.js';

const lookOn = (doc) => (doc?.documentElement ? activeLook(doc) : null);

export const defaultMotionMode = (doc = globalThis.document) => lookOn(doc)?.motion?.mode ?? DEFAULT_MOTION_MODE;
export const defaultDrawing = (doc = globalThis.document) => lookOn(doc)?.motion?.drawing ?? DEFAULT_DRAWING_ANIMATIONS;
export const defaultAccent = (doc = globalThis.document) => lookOn(doc)?.accent ?? DEFAULT_ACCENT;
export const defaultThemeMode = (doc = globalThis.document) => lookOn(doc)?.theme ?? 'system';
