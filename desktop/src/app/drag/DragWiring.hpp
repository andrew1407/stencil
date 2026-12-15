#pragma once
// The toolbar's drags reaching into the window (app/drag/DragWiring*.cpp): which icons drag and what each drop
// opens or applies, the canvas previews, and the colour, value and selector drops. Owned by ToolbarBuilder.
// Browser twin: browser/js/ui/bindings/controls/toolbarDrags.js.
#include <QAction>
#include <QToolButton>
#include <functional>
#include <memory>
#include <utility>

class QColor;
class QComboBox;
class QScrollArea;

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
  class SelectedLineBar;
  class SelectionPanel;
  struct Settings;
  struct ToolbarControls;
  struct WindowActions;
  struct WindowOverlays;
  struct WindowParts;

  class DragWiring {
   public:
    struct Hooks {
      WindowActions* acts = nullptr;
      ProjectNameBar* nameBar = nullptr;
      WindowOverlays* overlays = nullptr;
      WindowParts* parts = nullptr;
      ProjectHost* projectHost = nullptr;
      Settings* settings = nullptr;
      ToolbarControls* tools = nullptr;
      std::function<bool()> tearingDown;
      std::function<CanvasWidget*()> canvas;
      std::function<Notifications*()> notify;
      std::function<QScrollArea*()> scroll;
      std::function<SelectedLineBar*()> selectedLineBar;
      std::function<SelectionPanel*()> selPanel;
      std::function<DataExportController*()> dataExport;
      std::function<void(QToolButton*, const QColor&)> updateColorSwatch;
      std::function<QString(bool say)> viewerRefusal;
    };
    DragWiring(MainWindow& w, Hooks hooks) : w(w), hooks(std::move(hooks)) {}

    // What dragging an icon does: only the chat, dialog, canvas and zoom icons drag.
    void buildIconDrags();
    // The canvas as the line (`points` false) or point colour chip's drop: every line made to wear that colour.
    support::ColorArea colorDropArea(bool points);
    // The closed selectors lifting their value, once the selected-line bar stands (DragWiringSelects.cpp).
    void wireSelectDrags();
    // The copy of the scene `make` builds, shown over the canvas while a drag hovers it.
    CanvasPreview editPreview(std::function<std::shared_ptr<CanvasScene>(CanvasWidget&)> make);
    // Thickness and point size dragged between the toolbar, the Lines table, the selected-line bar and the canvas
    // (DragWiringValueDrags.cpp), and the colours the table's titles, the Blank, tint and bar swatches take,
    // previewed (DragWiringColorDrops.cpp). Run once, after the selection panel and the bar stand.
    void wireValueDrags();
    void wireColorDrops();
    // A Lines-table row's chip previewing a dragged colour: in the chip, and its line repainted on the canvas.
    void previewRowColor(support::ColorSwatch& swatch, int row, bool points);
    // The canvas as a drop making every line wear `color` (read as the drag starts) as its line or point colour.
    support::ColorArea linesColorArea(bool points, std::function<QColor()> color);

   private:
    // Its canvas icons, the Points and Lines boxes and the selectors' rows, each previewed over the canvas.
    void buildPreviewDrags(const std::function<QToolButton*(QAction*)>& iconFor,
                           const std::function<std::function<bool()>(QToolButton*)>& begin);
    // The selectors' rows dragged out of their open lists onto the canvas and the selectors of their kind.
    void wireSelectRowDrags();

    MainWindow& w;
    Hooks hooks;
  };

}  // namespace stencil::gui
