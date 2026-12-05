// The export-variant rows: their previews, the menu each option popup lists, and keeping them in
// step with the compare state and the split Copy/Download slot.
#include "ExportMenus.hpp"
#include "WindowActions.hpp"
#include "CanvasWidget.hpp"
#include "fileStore.hpp"
#include <QMenu>

namespace stencil::gui {

  // The rendered preview for one export-variant QAction; null for any action that isn't one of ours.
  QImage ExportMenus::exportVariantPreviewImage(QAction* act) const {
    struct Spec { QAction* action; const char* variant; };
    const Spec specs[] = {
        {hooks.acts->copyImage, "current"},
        {hooks.acts->saveImage, "current"},
        {hooks.acts->copyImageCurrentRow, "current"},
        {hooks.acts->saveImageCurrentRow, "current"},
        {hooks.acts->copyImageSplit, "split"},
        {hooks.acts->saveImageSplit, "split"},
        {hooks.acts->copyImageOriginal, "original"},
        {hooks.acts->copyImageTint, "tint"},
        {hooks.acts->saveImageOriginal, "original"},
        {hooks.acts->saveImageTint, "tint"},
    };
    for (const auto& s : specs)
      if (s.action == act) return hooks.canvas()->renderToImage(QString::fromLatin1(s.variant));
    return QImage();
  }

  // One export-variant menu, identical on every surface: "With Compare" (only while comparing), "Current"'s OWN row,
  // then the two fixed variants — Copy lists Filter Only before Original, Download the reverse (browser export/optionsMenu.js).
  void ExportMenus::populateExportVariantMenu(QMenu* menu, bool copy) {
    if (copy) {
      menu->addAction(hooks.acts->copyImageSplit);
      menu->addAction(hooks.acts->copyImageCurrentRow);
      menu->addAction(hooks.acts->copyImageTint);
      menu->addAction(hooks.acts->copyImageOriginal);
    } else {
      menu->addAction(hooks.acts->saveImageSplit);
      menu->addAction(hooks.acts->saveImageCurrentRow);
      menu->addAction(hooks.acts->saveImageOriginal);
      menu->addAction(hooks.acts->saveImageTint);
    }
    wireExportPreviewHover(menu);
  }

  // Two enabled actions cannot share a shortcut, so Ctrl+C/Ctrl+Shift+D moves onto the split
  // action while comparing.
  void ExportMenus::syncSplitCopyDownloadSlot() {
    const bool split = hooks.canvas()->isSplitCompare();
    hooks.acts->copyImageSplit->setVisible(split);
    hooks.acts->saveImageSplit->setVisible(split);
    // Idempotent: a moved shortcut leaves the source empty.
    auto moveShortcut = [](QAction* from, QAction* to) {
      if (!from->shortcut().isEmpty()) { to->setShortcut(from->shortcut()); from->setShortcut(QKeySequence()); }
    };
    if (split) {
      moveShortcut(hooks.acts->copyImage, hooks.acts->copyImageSplit);
      moveShortcut(hooks.acts->saveImage, hooks.acts->saveImageSplit);
    } else {
      moveShortcut(hooks.acts->copyImageSplit, hooks.acts->copyImage);
      moveShortcut(hooks.acts->saveImageSplit, hooks.acts->saveImage);
    }
    // "Current"'s own row carries a manual "\t"+combo hint mirroring the live primary combo
    // (browser: ctx-copy-img-current-hk swap).
    auto setRowHint = [](QAction* row, QAction* primary) {
      const QString combo = primary->shortcut().isEmpty()
          ? QString() : primary->shortcut().toString(QKeySequence::NativeText);
      row->setText(QStringLiteral("Current (Tint + Lines/Points)") +
                   (combo.isEmpty() ? QString() : QStringLiteral("\t") + combo));
    };
    setRowHint(hooks.acts->copyImageCurrentRow, hooks.acts->copyImage);
    setRowHint(hooks.acts->saveImageCurrentRow, hooks.acts->saveImage);
  }

  // Browser contextMenu.js syncState parity: rows that would render byte-identical to a sibling
  // hide.
  void ExportMenus::syncExportActions() {
    const bool hasImg = hooks.canvas()->hasImage();
    const bool hasLines = !hooks.canvas()->allLines().empty();
    hooks.acts->copyImage->setEnabled(hasImg);
    hooks.acts->saveImage->setEnabled(hasImg);
    hooks.acts->copyImageSplit->setEnabled(hasImg);
    hooks.acts->saveImageSplit->setEnabled(hasImg);
    hooks.acts->copyImageCurrentRow->setEnabled(hasImg);
    hooks.acts->saveImageCurrentRow->setEnabled(hasImg);
    hooks.acts->copyImageOriginal->setEnabled(hasImg);
    hooks.acts->copyImageTint->setEnabled(hasImg);
    hooks.acts->saveImageOriginal->setEnabled(hasImg);
    hooks.acts->saveImageTint->setEnabled(hasImg);
    const bool hasFilter = hooks.settings->imageFilter != QLatin1String("none");
    hooks.acts->copyImageTint->setVisible(hasFilter);
    hooks.acts->saveImageTint->setVisible(hasFilter);
    hooks.acts->copyImageCurrentRow->setVisible(hasLines);
    hooks.acts->saveImageCurrentRow->setVisible(hasLines);
    syncSplitCopyDownloadSlot();
    // Qt will not enable an invisible action.
    hooks.acts->shareImage->setEnabled(hasImg);
  }
}  // namespace stencil::gui
