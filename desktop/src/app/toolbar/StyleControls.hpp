#pragma once
#include <QColor>
#include <QString>
#include <functional>

namespace stencil::gui {

  class CanvasWidget;
  struct ContextMenuParts;
  struct Settings;
  struct ToolbarControls;

  // The default line style the toolbar and the context menu set: colour, thickness, point size
  // and dash, pushed to the canvas and saved, plus the compare view's selector state.
  class StyleControls {
   public:
    struct Hooks {
      std::function<CanvasWidget*()> canvas;
      Settings* settings = nullptr;
      ToolbarControls* tools = nullptr;
      ContextMenuParts* ctxMenu = nullptr;
      std::function<void()> persistSettings;
      std::function<void()> refreshActions;
    };
    explicit StyleControls(Hooks hooks) : hooks(std::move(hooks)) {}

    // Browser twin: drawingApp.js lineColor/lineThickness/pointSize/lineStyle handlers.
    void onLineStyleControlChanged();
    void setCompareModeUi(const QString& mode);
    void applyLineStyle(const QString& style);
    QColor effectiveDefaultPointColor() const;

   private:
    Hooks hooks;
  };

}  // namespace stencil::gui
