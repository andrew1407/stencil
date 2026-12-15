// The Top menu look window (Visuals ▸ Top menu look ▸ Edit…): the board of sections and items, the
// reset and the cancel/save pair. Desktop twin: dialogs/toolbarLook/ToolbarLookDialog.cpp.
import { icon } from '../icons.js';
import { escapeHtml } from '../escapeHtml.js';
import { toolbarItemDef, isLockedItem } from '../../core/settings/toolbarLayout.js';

export const NEW_SECTION_TIP = 'Drag an icon here to start a new section';
const LOCKED_TIP = ' · always shown: it opens this window';

export const toolbarLookInner = () => `
        <div class="app-modal tl-modal">
            <div class="settings-header">
                <h2>${icon('top-menu', { size: 18 })} Top menu look</h2>
                <button class="app-modal-close btn-icon-text" id="tl-close">${icon('x', { size: 14 })}<span>Close</span></button>
            </div>
            <div class="settings-body">
                <p class="tl-hint">Drag sections and icons to reorder them, or an icon into another section.
                    Click one to leave it out of the menu; click again to bring it back.
                    Double-click a section to bring back everything in it.</p>
                <div id="tl-board" class="tl-board"></div>
                <input id="tl-color-input" type="color" tabindex="-1" aria-hidden="true" class="tl-color-input">
            </div>
            <div class="settings-footer">
                <button id="tl-reset" class="btn-icon-text">${icon('rotate-ccw', { size: 14 })}<span>Reset All</span></button>
                <span class="footer-hint"></span>
                <button id="tl-cancel" class="btn-icon-text">${icon('x', { size: 14 })}<span>Cancel</span></button>
                <button id="tl-save" class="btn-icon-text tl-save">${icon('check', { size: 14 })}<span>Save</span></button>
            </div>
        </div>
    `;

const ICON_PX = 18;   // the menu's own glyph size (.btn-icon)

// The control the menu shows for it (common/config/toolbarLayout.json `look`).
const lookOf = (def) => def.look ?? (def.text ? 'field' : 'accent');

const words = (text) => (text ? `<span class="tl-words">${escapeHtml(text)}</span>` : '');
const glyph = (name) => (name ? icon(name, { size: ICON_PX }) : '');
const caption = (def) => (def.caption ? `<span class="tl-caption">${escapeHtml(def.caption)}</span>` : '');

// Each look's insides, drawn as its real control is: a select's arrow, a well's colour, a number's box, a tick.
const FACES = Object.freeze({
  select: (def) => `${caption(def)}<span class="tl-select">${glyph(def.icon)}${words(def.text)}${icon('chevron-down', { size: 14 })}</span>`,
  color: (def) => `${caption(def)}<span class="tl-swatch" style="background:${escapeHtml(def.swatch ?? '#ffffff')}"></span>${words(def.text)}`,
  number: (def) => `${caption(def)}<span class="tl-number">${escapeHtml(def.text ?? '')}</span>`,
  check: (def) => `<span class="tl-check">${icon('check', { size: 12 })}</span>${words(def.text)}`,
});
const plainFace = (def) => `${caption(def)}${glyph(def.icon)}${words(def.text)}`;
const faceOf = (def) => (FACES[lookOf(def)] ?? plainFace)(def);

const itemHtml = (sec, it) => {
  const def = toolbarItemDef(it.id);
  if (!def) return '';
  const isOff = it.hidden || sec.hidden;
  const tip = `${def.label}${isLockedItem(it.id) ? LOCKED_TIP : ''}`;   // what to do with it is the hint's to say
  const kind = `tl-look-${lookOf(def)}${def.caption ? ' tl-captioned' : ''}${def.text || def.caption ? '' : ' tl-icon-only'}`;
  return `<button type="button" class="tl-item ${kind}${isOff ? ' tl-off' : ''}"
      data-item="${it.id}" data-title="${escapeHtml(tip)}" aria-pressed="${!it.hidden}">${faceOf(def)}</button>`;
};

// A section's own title colour ('' = the theme's), on its caption alone: the palette chip keeps its ink.
const inked = (color) => (color ? ` style="color:${escapeHtml(color)};--section-ink:${escapeHtml(color)}"` : '');

const sectionHtml = (sec) => `
    <div class="tl-section${sec.hidden ? ' tl-off' : ''}" data-section="${escapeHtml(sec.id)}">
        <div class="tl-sec-head">
            <button type="button" class="tl-sec-title" aria-pressed="${!sec.hidden}"${inked(sec.color)}>${escapeHtml(sec.title)}</button>
            <button type="button" class="tl-rename tl-head-btn name-edit-btn" data-title="Rename section" aria-label="Rename ${escapeHtml(sec.title)}">${icon('pencil', { size: 14 })}</button>
            <button type="button" class="tl-color tl-head-btn name-edit-btn" data-title="Title color — double-click for the default" aria-label="Color of ${escapeHtml(sec.title)}">${icon('palette', { size: 14 })}</button>
            <button type="button" class="tl-color-reset tl-head-btn name-edit-btn" data-title="Default title color" aria-label="Default color for ${escapeHtml(sec.title)}"${sec.color ? '' : ' style="display:none"'}>${icon('rotate-ccw', { size: 14 })}</button>
        </div>
        <div class="tl-items">${sec.items.map((it) => itemHtml(sec, it)).join('')}</div>
    </div>`;

export const boardHtml = (layout) => `${layout.sections.map(sectionHtml).join('')}
    <div class="tl-new" data-title="${NEW_SECTION_TIP}" aria-label="${NEW_SECTION_TIP}">${icon('plus', { size: 18 })}</div>`;
