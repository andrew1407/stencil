import { wireNameEditor } from '../../../utils.js';
import { revealInPlace } from '../../motion/control/modeGhost.js';
import { validateProjectName } from '../../../core/parse/validation.js';
import { updateProjectTitle } from '../../projects/window/projectTitle.js';
export function wireProjectNameField(app) {
  const nameInput = document.getElementById('project-name-input');
  const nameEdit = document.getElementById('project-name-edit');
  const nameAccept = document.getElementById('project-name-accept');
  const nameCancel = document.getElementById('project-name-cancel');
  if (nameInput && nameAccept && nameCancel) {
    const currentName = () => (app.activeProjectId != null ? (app.storage.store.getMeta(app.activeProjectId)?.name || '') : '');
    // Only a saved (non-incognito) project can be renamed.
    const canRename = () => app.activeProjectId != null && !app.storage.incognito;
    const endEdit = () => {
      app.nameEditing = false;
      nameInput.readOnly = true;
      // ✓/✗ leave in the motion in force, read before the display flip hides them.
      revealInPlace(nameAccept, false);
      revealInPlace(nameCancel, false);
      nameAccept.style.display = 'none';
      nameCancel.style.display = 'none';
      updateProjectTitle(app, true);   // restore value + ✎ visibility
    };
    const beginEdit = () => {
      if (!canRename() || app.nameEditing) return;
      app.nameEditing = true;
      nameInput.readOnly = false;
      if (nameEdit) nameEdit.style.display = 'none';
      const colorBtn = document.getElementById('project-color-btn');
      if (colorBtn) colorBtn.style.display = 'none';
      const copyBtn = nameInput.parentElement?.querySelector('#project-name-copy-btn');
      if (copyBtn) copyBtn.style.display = 'none';
      nameAccept.style.display = '';
      nameCancel.style.display = '';
      // …and arrive once shown (the projects-modal rename editor's twin).
      revealInPlace(nameAccept, true);
      revealInPlace(nameCancel, true);
      app.nameEditor?.refresh();     // set ✓ enabled/disabled for the starting value
      nameInput.focus();
      nameInput.select();
    };
    app.nameEditor = wireNameEditor(nameInput, nameAccept, nameCancel, {
      alwaysShow: true,                // edit-mode controls ✓/✗ visibility, not change-detection
      current: currentName,
      validate: (v) => validateProjectName(app.storage.store, v, app.activeProjectId),
      commit: (v) => {
        if (app.activeProjectId != null) app.projectTransfer.renameProject(app.activeProjectId, v);   // syncs imageBaseName itself
        endEdit();
      },
      cancel: () => endEdit(),
    });
    nameInput.addEventListener('dblclick', () => beginEdit());
    if (nameEdit) nameEdit.addEventListener('click', () => beginEdit());
    // ✎/🎨/copy reveal on hover in the motion in force (desktop parity: setPaintedOut); .name-hover flips their visibility.
    {
      const field = nameInput.closest('.project-name-field');
      const revealable = () => [nameEdit, document.getElementById('project-color-btn'),
        field?.querySelector('#project-name-copy-btn')]
        .filter((b) => b && b.style.display !== 'none');
      if (field) {
        field.addEventListener('mouseenter', () => {
          field.classList.add('name-hover');
          for (const b of revealable()) revealInPlace(b, true, { brisk: true });
        });
        field.addEventListener('mouseleave', () => {
          // Photographed or measured before the class hides them.
          for (const b of revealable()) revealInPlace(b, false, { brisk: true });
          field.classList.remove('name-hover');
        });
      }
    }
    // A real click-away (the ✓/✗ buttons prevent their own mousedown, so they don't
    // blur) discards the in-progress rename.
    nameInput.addEventListener('blur', () => { if (app.nameEditing) endEdit(); });
  }
}
