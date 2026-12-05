// The copy/download-image toolbar buttons keep their plain click (the primary variant) and
// gain a dust-animated options list for the others, opened by the same gestures every
// modal-opening toolbar icon uses (popover.js). Alt+hover previews a row (preview.js).
import { wireAltPreview, hideExportPreview, clearAltPreviewHover } from './preview.js';
import { icon } from '../icons.js';
import { keysHtml } from '../tip/content.js';
import { hotkeys } from '../../core/settings/hotkeys.js';
import { formatCombo } from '../../utils.js';
import { EXPORT_VARIANTS, EXPORT_VARIANT_LABELS, EXPORT_VARIANT_ICONS,
         exportVariantState } from './variants.js';
import { wireTriggerMenu } from '../popup/triggerMenu.js';

// `hotkeyIds` maps a variant to its hotkeysConfig.json id (a row with no live binding shows
// none); rows, order and availability come from variants.js.
export function wireExportOptionsMenu(trigger, app, { run, currentIcon = 'copy', hotkeyIds = {} } = {}) {
  if (!trigger) return;

// Whichever variant the plain click means right now.
  const primaryVariant = () => exportVariantState(app).primary;

// Reuses the context menu's inner row shape (.ctx-icon / .ctx-label / .ctx-hotkey) so
// components/ctx/assistant.css covers both; the row itself stays .accent-dd-opt.
  const build = (menu) => {
    menu.innerHTML = '';
    const state = exportVariantState(app);
    for (const v of EXPORT_VARIANTS.filter((x) => state.show[x])) {
      const li = document.createElement('li');
      li.className = 'accent-dd-opt';
      li.setAttribute('role', 'option');
// 'current' and 'split' share one shortcut — only the primary one shows it; 'original'
// and 'tint' carry their own.
      const hkId = v === 'split' ? hotkeyIds.current : hotkeyIds[v];
      const sharesPrimarySlot = v === 'current' || v === 'split';
      const combo = hkId && (!sharesPrimarySlot || v === state.primary) && hotkeys.get(hkId);
      li.innerHTML = `<span class="ctx-icon">${icon(v === 'current' ? currentIcon : EXPORT_VARIANT_ICONS[v])}</span>` +
        `<span class="ctx-label">${EXPORT_VARIANT_LABELS[v]}</span>` +
        (combo ? `<span class="ctx-hotkey">${keysHtml(formatCombo(combo, hotkeys.isMac), hotkeys.isMac)}</span>` : '');
      li.addEventListener('click', () => { close(); run(v); });
      wireAltPreview(li, app, v);
      menu.appendChild(li);
    }
  };

  // Alt released over the list lingers until the pointer leaves it, like a mini window.
  const { close } = wireTriggerMenu(trigger, {
    canOpen: () => !!app.image,
    build,
    onClose: () => { hideExportPreview(); clearAltPreviewHover(); },
    openFull: () => run(primaryVariant()),
    scrollbar: true,
  });
}
