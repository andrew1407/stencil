import { notify, supportsShareFiles } from '../../utils.js';
import { icon } from '../icons.js';
import { setChecked, swapCheckGlyph } from '../control/swap.js';
import { wireAltPreview } from '../export/preview.js';
import { EXPORT_VARIANTS } from '../export/variants.js';
import { pasteOver } from '../pair/guest/target.js';
import { confirmCloseProject } from '../projects/closeProject.js';
import { startDrawingMode, setDrawMode, stopDrawingMode } from '../../core/draw/mode.js';
import { copyProjectButton } from '../toolbar/copyMenu.js';
import { viewerRefuses } from '../../core/app/viewerLock.js';
import { replaceQuestion } from '../../core/image/loadFlow.js';
import { layoutTooLarge, LAYOUT_TOO_LARGE } from '../../core/layout.js';

// The context menu's image, layout, clipboard, draw and project rows.
export const wireCtxActions = (app, { menu, closeMenu, wireSubmenu }) => {

  // Nested submenu parents: the top-level loop only wires direct menu children.
  wireSubmenu(menu.querySelector('#ctx-copy-img'), menu.querySelector('#ctx-copy-img-sub'));
  wireSubmenu(menu.querySelector('#ctx-dl-img'), menu.querySelector('#ctx-dl-img-sub'));

  // Each variant row copies/downloads its own literal variant; Alt+hover previews it.
  const IMG_ACTIONS = [
    ['ctx-copy-img-', v => app.export.copyImageToClipboard(v)],
    ['ctx-dl-img-', v => app.export.saveImage(v)],
  ];
  for (const [prefix, run] of IMG_ACTIONS) {
    for (const v of EXPORT_VARIANTS) {
      const item = menu.querySelector(`#${prefix}${v}`);
      item.addEventListener('click', () => { closeMenu(); run(v); });
      wireAltPreview(item, app, v);
    }
  }

  const shareItem = menu.querySelector('#ctx-share-img');
  if (shareItem && supportsShareFiles()) shareItem.style.display = '';
  // shareImage() first, closeMenu() after: the Web Share API needs the call inside the
  // click's user-activation window, and the close flight is dead weight ahead of it.
  shareItem?.addEventListener('click', () => {
    app.export.shareImage(); closeMenu();
  });

  // Make a Copy: each scope row opens the copy confirmation, grown out of the row, and closes into
  // the toolbar's copy button (up, when the toolbar is folded away).
  for (const row of menu.querySelectorAll('[data-copy-scope]')) {
    row.addEventListener('click', () => {
      const at = row.getBoundingClientRect();
      closeMenu();
      document.querySelector('stencil-copy-project-modal')?.openFor({ id: null, what: row.dataset.copyScope },
        { from: at, backTo: copyProjectButton });
    });
  }

  menu.querySelector('#ctx-dl-layout').addEventListener('click', () => {
    closeMenu(); app.export.downloadJSON();
  });

  menu.querySelector('#ctx-ul-layout').addEventListener('click', () => {
    closeMenu(); if (!viewerRefuses(app)) document.getElementById('upload-json').click();
  });

  menu.querySelector('#ctx-copy-layout').addEventListener('click', () => {
    closeMenu(); app.export.copyLayoutToClipboard();
  });

  menu.querySelector('#ctx-paste-img').addEventListener('click', async () => {
    closeMenu();
    if (viewerRefuses(app)) return;
    try {
      const items = await navigator.clipboard.read();
      for (const item of items) {
        const imgType = item.types.find(t => t.startsWith('image/'));
        if (imgType) {
          const blob = await item.getType(imgType);
          const file = new File([blob], 'pasted-image.png', { type: imgType });
          if (!(await pasteOver(app, file, () => app.confirm(replaceQuestion(app, 'Replace current image with pasted image?'), { title: 'Replace image', confirmIcon: 'paste' })))) {
            notify('Image paste canceled', 'info');
            return;
          }
          notify('Image pasted from clipboard', 'ok');
          return;
        }
      }
      notify('No image found in clipboard', 'fail');
    } catch (err) {
      notify('Clipboard read failed: ' + (err.message || err), 'fail');
    }
  });

  menu.querySelector('#ctx-paste-layout').addEventListener('click', async () => {
    closeMenu();
    try {
      const text = await navigator.clipboard.readText();
      if (!text || layoutTooLarge(text)) { notify(text ? LAYOUT_TOO_LARGE : 'Clipboard is empty', 'fail'); return; }
      let data = null;
      try {
        data = JSON.parse(text);
      } catch {
        /* not JSON — left as null, the guard below notifies the user */
      }
      if (!data || !Array.isArray(data.lines)) {
        notify('Clipboard does not contain a layout JSON', 'fail');
        return;
      }
      app.export.applyPastedLayout(data);
    } catch (err) {
      notify('Clipboard read failed: ' + (err.message || err), 'fail');
    }
  });

  menu.querySelector('#ctx-draw-toggle').addEventListener('click', () => {
    closeMenu();
    if (app.isDrawing) stopDrawingMode(app);
    else if (app.image) startDrawingMode(app);
  });

  // Switch to that mode and start drawing; a selected line is continued (one-shot).
  menu.querySelector('#ctx-draw-line').addEventListener('click', () => {
    closeMenu();
    if (!app.image) { notify('Load an image first', 'fail'); return; }
    setDrawMode(app, 'line');
    startDrawingMode(app);
    notify('Drag to draw a line', 'info');
  });

  menu.querySelector('#ctx-draw-rect').addEventListener('click', () => {
    closeMenu();
    if (!app.image) { notify('Load an image first', 'fail'); return; }
    setDrawMode(app, 'rect');
    startDrawingMode(app);
    notify('Drag to draw a rectangle', 'info');
  });

  menu.querySelector('#ctx-show-points').addEventListener('click', () => {
    app.showPoints = !app.showPoints;
    setChecked(document.getElementById('show-points'), app.showPoints);
    app.renderer.redraw(); app.storage.saveSoon();
    swapCheckGlyph(menu.querySelector('#ctx-chk-points'), app.showPoints ? icon('check', { size: 14 }) : '');
  });

  menu.querySelector('#ctx-show-lines').addEventListener('click', () => {
    app.showLines = !app.showLines;
    setChecked(document.getElementById('show-lines'), app.showLines);
    app.renderer.redraw(); app.storage.saveSoon();
    swapCheckGlyph(menu.querySelector('#ctx-chk-lines'), app.showLines ? icon('check', { size: 14 }) : '');
  });

  menu.querySelector('#ctx-clear-lines').addEventListener('click', () => {
    closeMenu();
    app.clearAllLines();
  });
};

// Close Project: asked first, as its hotkey is (projects/closeProject.js).
export const wireCtxCloseProject = (app, { menu, closeMenu }) => {
  menu.querySelector?.('#ctx-close-project')?.addEventListener('click', () => { closeMenu(); confirmCloseProject(app); });
};
