// Topbar project name + the image-info line.
import { icon } from '../../icons.js';
import { revealControls } from '../../motion/control/revealControls.js';
import { incognitoBeam } from '../../canvas/incognitoBeam.js';
import { activeIsBlank } from '../../../core/image/blankImage.js';
import { syncProjectUrl } from './projectUrl.js';
import { isPairAddress } from '../../../core/connection/urlRules.js';
import { hostBadgeLabel } from '../../pair/guest/target.js';

// The project-colour picker's colour on trial: painted only while the project and its stored
// colour are the ones it was tried on, so a commit or any other write ends it.
let trial = null;
export const previewProjectColor = (app, color) => {
  const id = app.activeProjectId;
  trial = color && id != null ? { id, base: app.storage.store.getMeta(id)?.color || '', color } : null;
  updateProjectTitle(app);
};

// Editable only with a saved active project. `force` re-syncs even while focused
// (commit/cancel); the default respects focus so updateButtons() can't clobber typing.
export const updateProjectTitle = (app, force = false) => {
  let name = '';
  let editable = false;
  if (app.storage.incognito) {
    name = 'Incognito';
  } else if (app.activeProjectId != null) {
    name = app.storage.store.getMeta(app.activeProjectId)?.name || app.imageBaseName || 'Untitled';
    editable = true;
  } else if (app.image) {
    name = app.imageBaseName || 'Untitled';
  }
  document.title = name ? `${name} — Stencil` : 'Stencil';
  syncProjectUrl(app);
  const input = document.getElementById('project-name-input');
  const editBtn = document.getElementById('project-name-edit');
  if (input && (force || document.activeElement !== input)) {
    input.value = name;
    // Shrink-wrap the field to the name; editing keeps a roomier box.
    input.size = Math.max(8, Math.min(30, (app.nameEditing ? 24 : name.length) || 10));
    // `editable` only gates the rename affordance; the field stays read-only until edit mode.
    input.disabled = !editable;
    if (!app.nameEditing) input.readOnly = true;
    input.placeholder = editable ? 'Untitled' : (app.storage.incognito ? 'Incognito (unsaved)' : 'No project');
    if (editBtn && !app.nameEditing) editBtn.style.display = editable ? '' : 'none';
    app.nameEditor?.refresh();
  }
  // Unset falls back to the CSS neutral grey; the swatch shows only for a saved project.
  if (input) {
    const stored = (editable && app.activeProjectId != null)
      ? (app.storage.store.getMeta(app.activeProjectId)?.color || '')
      : '';
    const projColor = editable && trial?.id === app.activeProjectId && trial.base === stored ? trial.color : stored;
    // The legibility shadow is CSS-only (--project-name-shadow) so it re-flips on theme toggle.
    input.style.color = projColor || '';
    input.style.textShadow = '';
    const colorBtn = document.getElementById('project-color-btn');
    if (colorBtn && !app.nameEditing) {
      colorBtn.style.display = editable ? '' : 'none';
      // The chip is accent-filled, so an uncoloured project's glyph is white like the pencil's.
      colorBtn.style.color = projColor || '#fff';
    }
    // The copy-name chip shows whenever there is a named picture, incognito included.
    const copyBtn = input.parentElement?.querySelector('#project-name-copy-btn');
    if (copyBtn && !app.nameEditing) copyBtn.style.display = app.image && name ? '' : 'none';
  }
  // Outside edit mode the ✓/✗ rename controls must never linger.
  if (!app.nameEditing) {
    const a = document.getElementById('project-name-accept');
    const c = document.getElementById('project-name-cancel');
    if (a) a.style.display = 'none';
    if (c) c.style.display = 'none';
  }
  // A golden badge by the name + a golden outline on the canvas.
  // A host's own project, linked through its own pairing, stays a plain local one to its user.
  // A pairing's link counts only while the pairing lasts, and an editor with no picture holds no project.
  const paired = isPairAddress(app.remoteLink?.address);
  const ended = paired && !app.pairing?.active;
  const remote = !app.image || ended || (paired && app.pairing?.state.role === 'host') ? null : app.remoteLink;
  const badge = document.getElementById('project-remote-badge');
  if (badge) {
    badge.style.display = remote ? 'inline-flex' : 'none';
    if (remote) badge.dataset.title = paired ? `Editing a project shared by ${hostBadgeLabel(app, remote.address)}` : `Editing a project stored on ${remote.address}`;
    badge.innerHTML = icon(paired ? 'peers' : 'server', { size: 13 });
  }
  const canvasViewport = document.getElementById('canvas-viewport');
  canvasViewport?.classList.toggle('remote-editing', !!remote);
  canvasViewport?.classList.toggle('pair-editing', !!remote && paired);
};

// The size text and the incognito pair STAND in the line, hidden rather than rebuilt: a
// flight photographs a box already there, and rewriting the size must not take them with it.
const infoParts = (info) => {
  if (info.__infoParts) return info.__infoParts;
  const size = document.createTextNode('');
  // The divider exists only with the tag it separates. Decoration, hidden from assistive tech.
  const sep = document.createElement('span');
  sep.className = 'info-divider';
  sep.setAttribute('aria-hidden', 'true');
  sep.textContent = '|';
  sep.style.display = 'none';
  const tag = document.createElement('span');
  tag.className = 'info-incognito';
  // The app's own glyph, not an emoji: identical on every platform, and it takes the
  // tag's accent colour via stroke="currentColor".
  tag.innerHTML = `${icon('incognito', { size: 13 })}<span>Incognito — not saved</span>`;
  tag.style.display = 'none';
  info.textContent = '';
  info.append(size, sep, tag);
  info.__infoParts = { size, sep, tag };
  return info.__infoParts;
};

export const updateInfo = (app) => {
  const info = document.getElementById('image-info');
  const blankBtn = document.getElementById('blank-color-btn');
  const blankSwatch = document.getElementById('blank-color-swatch');
  const isBlank = activeIsBlank(app);
  const { size, sep, tag } = infoParts(info);
  // The shortcut hints live in the "?" popup (hints-btn), not this bar.
  size.nodeValue = app.image
    ? `Image Size: ${app.canvas.width} × ${app.canvas.height} px${isBlank ? '  ·  blank' : ''}`
    : 'No image loaded. Upload an image to start.';
  // data-size keeps the "?" bubble reading the size line alone.
  info.dataset.size = size.nodeValue;
  // Both come and go in the selected motion: dust, the slot alone in `slide`, nothing under `none`.
  const shown = !!app.storage.incognito;
  incognitoBeam(shown);
  revealControls(sep, shown, 'inline');
  // Neon frames the badge whole, its rim clear of the words and the glyph.
  revealControls(tag, shown, 'inline-flex', { whole: true });
  if (blankBtn) blankBtn.style.display = (app.image && isBlank) ? 'inline-flex' : 'none';
  if (blankSwatch && isBlank) blankSwatch.style.background = app.blankColor || '#ffffff';
};

