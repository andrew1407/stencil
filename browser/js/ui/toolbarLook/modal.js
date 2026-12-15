// The Top menu look window: edits a copy of the saved toolbar layout and hands it to the live toolbar
// only on Save; Cancel and Close drop the copy. Desktop twin: dialogs/toolbarLook/ToolbarLookDialog.cpp.
import { StencilElement, hostTag, define, wireModalShell } from '../base.js';
import { notify } from '../../utils.js';
import { toolbarLookInner } from './markup.js';
import { wireBoard } from './board.js';
import { TOOLBAR_ITEM_IDS } from '../toolbar/arrange.js';
import {
  loadToolbarLayout, saveToolbarLayout, defaultToolbarLayout, sameToolbarLayout,
} from '../../core/settings/toolbarLayout.js';

export class StencilToolbarLookModal extends StencilElement {
  #open = null;
  #close = null;
  // `from`: the control the window grows out of (Visuals ▸ Top menu look ▸ Edit…).
  open(from) { this.#open?.(from); }
  toggle(from) { if (this.classList.contains('modal-open')) this.#close?.(); else this.open(from); }
  static inner() { return toolbarLookInner(); }
  static template() { return hostTag('stencil-toolbar-look-modal', 'id="toolbar-look-modal-overlay" class="app-modal-overlay"', StencilToolbarLookModal.inner()); }

  wire(app) {
    const part = (id) => this.querySelector(`#${id}`);
    const overlay = this;
    const saveBtn = part('tl-save');
    const resetBtn = part('tl-reset');
    let saved = loadToolbarLayout(TOOLBAR_ITEM_IDS);

    const sync = (layout) => {
      saveBtn.disabled = sameToolbarLayout(layout, saved);
      resetBtn.disabled = sameToolbarLayout(layout, defaultToolbarLayout(TOOLBAR_ITEM_IDS));
    };
    const board = wireBoard(part('tl-board'), { onChange: sync, colorInput: part('tl-color-input') });

    let opener = null;
    const shell = wireModalShell(overlay, null, part('tl-close'), {
      stacked: true,
      originEl: () => opener,
      onOpen: () => {
        saved = loadToolbarLayout(TOOLBAR_ITEM_IDS);
        board.set(saved);
        sync(saved);
      },
    });

    this.#open = (from) => { opener = from; shell.open(from, null, { stacked: true }); };
    this.#close = () => shell.close();
    part('tl-cancel').addEventListener('click', () => shell.close());
    saveBtn.addEventListener('click', () => {
      saved = saveToolbarLayout(board.get(), TOOLBAR_ITEM_IDS);
      shell.close();
      notify('Top menu look saved', 'ok');
    });
    resetBtn.addEventListener('click', async () => {
      const yes = await app.confirm('Put every section and icon of the top menu back where it started, with its first name and color, and show them all?',
        { title: 'Reset the top menu look', danger: true, confirmLabel: 'Reset', confirmIcon: 'rotate-ccw' });
      if (!yes) return;
      const fresh = defaultToolbarLayout(TOOLBAR_ITEM_IDS);
      board.set(fresh);
      sync(fresh);
    });
  }
}
define('stencil-toolbar-look-modal', StencilToolbarLookModal);
