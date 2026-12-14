#pragma once
#include <QHash>
#include <QList>
#include <QPointer>
#include <QToolButton>
#include <QString>
#include <functional>
#include <memory>
#include <utility>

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

namespace stencil::support { struct ColorArea; struct ColorSwatch; }

namespace stencil::gui {

  class CanvasScene;
  class CanvasWidget;
  struct CanvasPreview;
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
    ToolbarBuilder(MainWindow& w, Hooks hooks) : w(w), hooks(std::move(hooks)) {}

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
    // What dragging an icon does (app/drag): only the chat, dialog, canvas and zoom icons drag.
    void buildIconDrags();
    // Its canvas icons, the Points and Lines boxes and the selectors' rows, each previewed over the canvas.
    void buildPreviewDrags(const std::function<QToolButton*(QAction*)>& iconFor,
                           const std::function<std::function<bool()>(QToolButton*)>& begin);
    // The canvas as the line (`points` false) or point colour chip's drop: every line made to wear that colour.
    support::ColorArea colorDropArea(bool points);
    // The selectors' rows dragged out of their open lists onto the canvas and the selectors of their kind, and
    // (once the selected-line bar stands) the closed selectors lifting their value (ToolbarBuilderSelects.cpp).
    void wireSelectRowDrags();
    void wireSelectDrags();
    // The copy of the scene `make` builds, shown over the canvas while a drag hovers it.
    CanvasPreview editPreview(std::function<std::shared_ptr<CanvasScene>(CanvasWidget&)> make);
    // Thickness and point size dragged between the toolbar, the Lines table, the selected-line bar and the canvas
    // (ToolbarBuilderValueDrags.cpp), and the colours the table's titles, the Blank, tint and bar swatches take,
    // previewed (ToolbarBuilderColorDrops.cpp). Run once, after the selection panel and the bar stand.
    void wireValueDrags();
    void wireColorDrops();
    // A Lines-table row's chip previewing a dragged colour: in the chip, and its line repainted on the canvas.
    void previewRowColor(support::ColorSwatch& swatch, int row, bool points);
    // The canvas as a drop making every line wear `color` (read as the drag starts) as its line or point colour.
    support::ColorArea linesColorArea(bool points, std::function<QColor()> color);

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
    QList<QPointer<QToolButton>> imageButtons;
  };

}  // namespace stencil::gui
