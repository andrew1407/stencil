#pragma once
#include <QImage>
#include <QPoint>
#include <functional>

class QAction;
class QMenu;
class QWidget;

namespace stencil::gui {

  class CanvasWidget;
  struct Settings;
  struct WindowActions;

  // The Save/Copy Image option menus: their variant rows (current, with compare, original, filter
  // only), the hover preview of each, and the popups off the toolbar's split buttons.
  class ExportMenus {
   public:
    struct Hooks {
      QWidget* window = nullptr;   // the popups' parent, and the tree the toolbar buttons are found in
      WindowActions* acts = nullptr;
      std::function<CanvasWidget*()> canvas;
      const Settings* settings = nullptr;
    };
    explicit ExportMenus(Hooks hooks) : hooks(std::move(hooks)) {}

    // Once buildToolbar() has the buttons, before their drags (the drag must see a press first).
    void wireExportOptionsPopups();
    // The Download (or, `copy`, the Copy image) button's options list with its top-left on `global` (GLOBAL),
    // as a drag drops it.
    void popupOptionsAt(const QPoint& global, bool copy);
    void wireExportPreviewHover(QMenu* menu);
    void populateExportVariantMenu(QMenu* menu, bool copy);
    QImage exportVariantPreviewImage(QAction* act) const;

    // Must run after applyTheme too — styleActionIcons() resets the split action's icon.
    void syncSplitCopyDownloadSlot();
    void syncExportActions();

   private:
    Hooks hooks;
  };

}  // namespace stencil::gui
