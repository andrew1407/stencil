#pragma once
#include <QString>
#include <functional>
#include <utility>

class QCheckBox;
class QColor;
class QHBoxLayout;
class QMainWindow;
class QMenu;
class QPoint;
class QScrollArea;
class QWidgetAction;

namespace stencil::gui {

  class CanvasWidget;
  class ChatSessionController;
  class EditorView;
  class ExportMenus;
  class FullscreenMode;
  class Notifications;
  class ProjectHost;
  class ScriptHost;
  class StayOpenMenu;
  class StyleControls;
  class ThemePainter;
  class UnitsController;
  struct ContextMenuParts;
  struct PaintedTheme;
  struct RemoteState;
  struct Settings;
  struct ToolbarControls;
  struct WindowActions;
  struct WindowOverlays;

  // Browser browser/js/ui/contextMenu/contextMenu.js: builds the canvas menu's rows into the window's
  // ContextMenuParts, syncs them to the editor state and raises the menu.
  class CanvasContextMenu {
   public:
    struct Hooks {
      QMainWindow* window = nullptr;   // the menu's and its rows' parent
      WindowActions* acts = nullptr;
      ContextMenuParts* ctxMenu = nullptr;
      WindowOverlays* overlays = nullptr;
      PaintedTheme* painted = nullptr;
      ProjectHost* projectHost = nullptr;
      RemoteState* remote = nullptr;
      Settings* settings = nullptr;
      ToolbarControls* tools = nullptr;
      UnitsController* units = nullptr;
      ExportMenus* exportMenus = nullptr;
      FullscreenMode* fullscreen = nullptr;
      ScriptHost* scriptHost = nullptr;
      StyleControls* styleControls = nullptr;
      ThemePainter* theme = nullptr;
      EditorView* view = nullptr;
      std::function<CanvasWidget*()> canvas;
      std::function<Notifications*()> notify;
      std::function<QScrollArea*()> scroll;
      std::function<ChatSessionController*()> chatSession;
      std::function<void(const QString& mode, bool asUndoStep)> applyImageFilter;
      std::function<void(const QColor& color, bool asUndoStep)> applyTintColor;
      std::function<void()> persistSettings;
    };
    explicit CanvasContextMenu(Hooks hooks) : w(*hooks.window), hooks(std::move(hooks)) {}

    void showContextMenu(const QPoint& globalPos);
    void syncContextActions();
    void buildContextActions();
    void buildDrawNowActions();
    void buildContextStyleActions();
    void buildStyleSpins();    // the point-size and thickness rows, kept in step with the toolbar
    void buildFilterRows();    // the filter radios and the tint picker
    void buildContextTooltipActions();
    void buildUnitActions();
    QHBoxLayout* makeContextMenuRow(QWidgetAction*& act, int topM = 4, int botM = 4);
    void addContextCheckRow(const QString& text, bool checked, QCheckBox*& box,
                            QWidgetAction*& act);

    void showContextMenuFromKeyboard();

   private:
    // showContextMenu's runs (CanvasContextMenuShow.cpp): Make a copy, Fullscreen, Close, Assistant and
    // Script (the script submenu returned); then Draw, Points/Lines and the four settings submenus.
    StayOpenMenu* addProjectAndAssistantRows(QMenu& menu);
    void addDrawAndStyleRows(QMenu& menu);
    QMainWindow& w;
    Hooks hooks;
  };

}  // namespace stencil::gui
