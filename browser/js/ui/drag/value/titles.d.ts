import type { DrawingApp } from '../../../core/drawingApp.js';
import type { ValueTarget } from './session.js';

/** Each title's data-col and the line property a colour or a number sets there. */
export declare const TITLE_KINDS: Readonly<Record<'line' | 'point', { color: 'color' | 'pointColor'; number: 'thickness' | 'pointSize' }>>;
export declare const titleTargets: (app: DrawingApp, type: 'color' | 'number', value: string | number, doc?: Document) => ValueTarget[];
