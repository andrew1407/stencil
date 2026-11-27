#pragma once
#include <QJsonObject>
#include <QString>
#include <functional>
#include "fileStore.hpp"  // stencil::gui::Settings + fileStore::LayoutMeta

class QWidget;

namespace stencil::gui {

  class CanvasWidget;
  class Notifications;

  // Layout/image export + clipboard IO, extracted from MainWindow. A plain helper with NO back-pointer: the project name
  // and layout meta come through the two callbacks. pasteImage() stays in MainWindow (it creates a project).
  class DataExportController {
  public:
    DataExportController(QWidget* parent, CanvasWidget* canvas, Notifications* notify,
                         const Settings* settings,
                         std::function<QString()> projectBaseName,
                         std::function<fileStore::LayoutMeta()> currentLayoutMeta);

    void downloadLayout();
    void uploadLayout();
    void copyLayout();
    void pasteLayout();
    // Confirm-replace + dimension-mismatch guard; shared with MainWindow's applyLayoutFromSource (--layout).
    void applyLayoutJson(const QJsonObject& obj);
    // The owner's refusal of a layout over this picture, already said (a viewer guest's host project, pair §6b).
    std::function<bool()> refused;
    // variant: "current" (tint + lines/points) | "original" | "tint" | "split" (needs a split compare view; no divider baked in).
    void saveImageFile(const QString& variant = "current");
    // Same four variants, same meaning (browser/desktop parity): "current" is always the plain edited image, compare or not.
    void copyImageToClipboard(const QString& variant = "current");
    // Native share sheet (browser export/service.js shareImage()) over a session-lifetime temp file; `anchor` is the Share
    // BUTTON, whose bounds place the macOS picker. `variant` "current" | "tint" | "original"; empty = the button's own render.
    void shareImage(QWidget* anchor, const QString& variant = QString());

  private:
    // True while a split compare view is showing.
    bool inSplitCompare() const;

    QWidget* parent;
    CanvasWidget* canvas;
    Notifications* notify;
    const Settings* settings;
    std::function<QString()> projectBaseName;
    std::function<fileStore::LayoutMeta()> currentLayoutMeta;
  };

}  // namespace stencil::gui
