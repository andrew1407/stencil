#pragma once
#include <QHash>
#include <QList>
#include <QPointer>
#include <QToolButton>
#include <QString>
#include <functional>
#include <memory>
#include <utility>

#include "DragWiring.hpp"
#include "toolbarLayout.hpp"

class QAction;
class QColor;
class QComboBox;
class QHBoxLayout;
class QMainWindow;
class QScrollArea;
class QLabel;
class QToolButton;
class QToolBar;
class QWidget;

namespace stencil::gui {

  class CanvasWidget;
  class DataExportController;
  class MainWindow;
  class Notifications;
  class ProjectHost;
  class ProjectNameBar;
  class ProjectTitleController;
  class SelectedLineBar;
  class SelectionPanel;
  class UnitsController;
  struct ContextMenuParts;
  struct Settings;
  struct ToolbarControls;
  struct WindowActions;
  struct WindowOverlays;
  struct WindowParts;

  // A section's caption in the skin's dress: the browser's spaced capitals, or aqua's plain 11px
  // bold (css/aqua/chrome.css .ctrl-section-label). Re-run on every skin change.
  void styleSectionCaption(QLabel* label);

  // Builds the editor's toolbar rows (browser toolbar.js) into the window's ToolbarControls and
  // wires each control to the window. Runs once, from the constructor.
  class ToolbarBuilder {
   public:
    struct Hooks {
      WindowActions* acts = nullptr;
      ContextMenuParts* ctxMenu = nullptr;
      ProjectNameBar* nameBar = nullptr;
      WindowOverlays* overlays = nullptr;
      WindowParts* parts = nullptr;
      ProjectHost* projectHost = nullptr;
      Settings* settings = nullptr;
      ToolbarControls* tools = nullptr;
      UnitsController* units = nullptr;
      bool* showCovered = nullptr;
      std::function<bool()> tearingDown;
      std::function<CanvasWidget*()> canvas;
      std::function<QMainWindow*()> editor;
      std::function<Notifications*()> notify;
      std::function<QScrollArea*()> scroll;
      std::function<SelectedLineBar*()> selectedLineBar;
      std::function<SelectionPanel*()> selPanel;
      std::function<QComboBox*()> zoom;
      std::function<DataExportController*()> dataExport;
      std::function<ProjectTitleController*()> projectTitle;
      std::function<void(const QString& mode, bool asUndoStep)> applyImageFilter;
      std::function<void(const QColor& color, bool asUndoStep)> applyTintColor;
      std::function<QWidget*(QAction*)> buttonForAction;
      std::function<void()> fitToWindow;
      std::function<void()> persistSettings;
      std::function<void(QToolButton*, const QColor&)> updateColorSwatch;
      std::function<QString(bool say)> viewerRefusal;
    };
    ToolbarBuilder(MainWindow& w, Hooks hooks);

    void buildToolbar();
    // Call order preserves the addToolBar/addToolBarBreak row sequencing.
    void buildMainToolbar();
    void buildHeaderRow();
    void buildControlsPill();   // the header's "⌃ Controls" pill, after the logo
    void buildLogoStage();
    void buildToolSectionsRow();
    void buildImageFilterControls();   // its Edit section's filter combo and tint chip; the Start/Stop and Fit buttons
    void buildDrawAndZoomButtons();
    // A raised button running `act`, at the toolbar's icon size (the Fit, Clear lines and Open Image buttons).
    void dressActionButton(QToolButton* btn, QAction* act, Qt::ToolButtonStyle style = Qt::ToolButtonIconOnly);
    void buildFormulaFields();
    void buildPageFitCombos();
    QToolBar* toolRow() const;
    QWidget* makeToolSection(const QString& title, const QList<QAction*>& actions,
                             const QList<QWidget*>& extras = {}, const QList<QWidget*>& leading = {});
    void buildProjectNameGroup(QToolBar* bar);
    // The "?" comes or goes by its slot's width, the name beside it sliding (browser toolbar.js slideHint).
    void slideStatusHint(bool show);
    void wireShareButtonMenu();
    // The name group's ✓/✗ (hidden until edit mode) and the field's edit wiring (ToolbarBuilderName.cpp).
    void buildNameEditChips(QHBoxLayout* nameLay);
    void wireNameField();
    void buildNameCopyChip(QHBoxLayout* nameLay, const std::function<void(QToolButton*)>& sizeToRow);
    void buildPageFormulaToolbar();
    void buildStyleToolbar();
    void wireStyleColorChips();   // its colour chips (pick, double-click reset, drag), then its sizes, style and filter
    void wireStyleControls();
    void buildDrawViewToolbar();
    void buildImageInfoBar();
    // The toolbar's drags (app/drag/DragWiring.hpp), wired once the rows and the selection panel stand.
    DragWiring& drags() { return dragWiring; }

    // A section's action button and the popover wiring (Alt-peek / dblclick / right-click) it shares with leading
    // widgets like Open Image (ToolbarBuilderSections.cpp).
    QToolButton* makeSectionButton(QAction* a, const QString& title, QWidget* rowWidget);
    void wireSectionPopover(QToolButton* btn, QAction* a);
    bool sectionButtonVisible(QAction* act, QToolButton* btn) const;
    // The buttons that show only with a picture (NEEDS_IMAGE_PROPERTY), tagged once at build.
    const QList<QPointer<QToolButton>>& needsImageButtons() const { return imageButtons; }

    // Visuals ▸ Top menu look (ToolbarBuilderArrange.cpp; browser ui/toolbar/arrange.js): the real widgets
    // move, an excluded one waits in a hidden holder. Each item's widgets in moving order; null where not built.
    QHash<QString, QList<QWidget*>> toolbarItemWidgets() const;
    void arrangeToolbar(const support::ToolbarLayout& layout);
    // The stored layout, when it differs from the one last laid out; an untouched toolbar is left exactly as built.
    void arrangeSavedToolbar();

   private:
    MainWindow& w;
    Hooks hooks;
    DragWiring dragWiring;
    QList<QPointer<QToolButton>> imageButtons;
  };

}  // namespace stencil::gui
