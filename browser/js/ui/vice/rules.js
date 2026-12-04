// The vice skin's table (config/vice.json) and the pure rules over it: the word's lines over the glyphs of
// webcore.json, laid over the map's open sea. DOM-free; desktop twin support/vice/, extension twin lib/vice/.
import VICE_DATA from '../../../../common/config/vice.json' with { type: 'json' };
import { WEBCORE } from '../webcore/rules.js';
import { wordLinesOf } from '../skin/rules.js';

export const VICE = VICE_DATA;
export const SKIN_NAME = 'vice';
export const OFF_TOAST = VICE.strings.off;
export const PROJECT_NAME = VICE.strings.project;
export const IMAGE_NAME = VICE.strings.imageName;

// The word as closed, locked, filled lines across the top of a w×h image, in pink with a dark rim.
export const wordLines = (w, h) => wordLinesOf(w, h, WEBCORE.word, VICE.word);
