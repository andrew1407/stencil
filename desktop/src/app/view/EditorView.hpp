#pragma once
#include <functional>
#include <limits>
#include <utility>
#include <QList>
#include <QPointer>
#include <QString>

class QGraphicsOpacityEffect;
class QLabel;
class QMainWindow;
class QScrollArea;
class QScrollBar;
class QTimer;
class QToolBar;
class QVariantAnimation;

namespace stencil::core {
  struct FormulaContext;
  struct PageMap;
  struct PageSize;
  struct Point;
  struct ProjectMeta;
  struct UnitFormat;
}

namespace stencil::gui {

  class CanvasWidget;
  class ChatDockHost;
  class DisintegrateOverlay;
  class DockChrome;
  class FullscreenMode;
  class MainWindow;
  class Notifications;
  class ProjectHost;
  class RemoteSyncController;
  class ToolbarBuilder;
  class UnitsController;
  struct Settings;
  struct ToolbarControls;
  struct WindowActions;
  struct ZoomView;

  // How the editor is viewed: zoom steps, scrolling and the scrollbars' reveal, the tool rows shown or
  // folded, and the page units the view reads in.
  class EditorView {
   public:
    struct Hooks {
      WindowActions* acts = nullptr;
      ProjectHost* projectHost = nullptr;
      Settings* settings = nullptr;
      ToolbarControls* tools = nullptr;
      UnitsController* units = nullptr;
      ChatDockHost* chatDockHost = nullptr;
      DockChrome* dockChrome = nullptr;
      FullscreenMode* fullscreen = nullptr;
      ToolbarBuilder* toolbarBuilder = nullptr;
      bool* toolbarsShown = nullptr;
      std::function<bool()> tearingDown;
      std::function<CanvasWidget*()> canvas;
      std::function<QMainWindow*()> editor;
      std::function<Notifications*()> notify;
      std::function<QScrollArea*()> scroll;
      std::function<QLabel*()> status;
      std::function<RemoteSyncController*()> remoteSync;
      std::function<core::PageSize()> currentPageDimensions;
      std::function<void()> fitToWindow;
      std::function<void()> onSelectionChanged;
      std::function<core::Point(double imageX, double imageY)> pageCoords;
      std::function<QString()> pageSizeValue;
      std::function<void()> persistSettings;
      std::function<void()> positionOverlayArrows;
      std::function<void()> reserveImageInfoHeight;
      std::function<void(double scale, bool syncCombo, bool reveal)> setZoom;
      std::function<void(bool animate)> spinControlsPill;
      std::function<core::UnitFormat()> unitFormat;
      std::function<void()> updateStatusIdle;
      std::function<QString(bool say)> viewerRefusal;
    };
    EditorView(MainWindow& w, Hooks hooks) : w(w), hooks(std::move(hooks)) {}

    void onHovered(double imageX, double imageY);
    void showLinesForDrawing();
    void onPageSizeChanged();
    // Either page-fit combo; the canvas is never stretched, only every page number re-maps.
    void onPageFitChanged();
    // The combos to the settings' fit, the anchor and the crop button shown as it asks; no signal.
    void syncPageFitControls();
    // Through the combos, as a pick there; an empty or unknown anchor keeps the current one.
    void applyPageFit(const QString& fit, const QString& anchor);
    core::PageMap pageMap() const;   // pixel → page (cm) under the current fit
    core::FormulaContext formulaContext() const;
    double currentLineLengthCm() const;
    void stampCanvasMeta(core::ProjectMeta& meta) const;
    void applyUnitToPageInputs();
    void applyUnitToPageCombo();
    void applyUnits(const QString& code);
    void syncUnitControls();   // the unit switches, then syncPageFitControls
    // The zoom as a press or a drag reads and holds it: shown about the view's centre, or put back.
    ZoomView zoomView();
    void setToolbarsVisible(bool on);
    void setToolbarsShown(bool show, bool animate);
    void animateBarsHeight(const QList<QToolBar*>& bars, bool show);
    void scrollTo(int x, int y);
    // The zoom and the image point under the viewport's centre; `fit` while the picture sits at its fit.
    struct ViewAnchor { double scale = 0; bool fit = false; double x = 0, y = 0; };
    double fitScale() const;
    double fitShown = -1;   // the scale the last fitToWindow applied; a picture still at it follows its room
    // The zoom a save writes: 0 while the picture sits at its fit, which reopens as the fit (browser projectMeta.js).
    double savedZoom() const;
    void followFit();
    // The user's fit (the Fit action): eased to the fit scale with the view sliding home, landing through fitToWindow.
    void zoomToFit();
    QPointer<QVariantAnimation> fitAnim;   // gone with the animation it names
    ViewAnchor viewAnchor() const;
    // Back to the anchor's zoom with its point centred; a fitted anchor refits instead.
    void restoreAnchor(const ViewAnchor& a);
    // The same, eased as zoomToFit eases (instant when motion is off): a fit preview's way back (app/drag).
    void glideToAnchor(const ViewAnchor& a);
    // A QGraphicsOpacityEffect per bar: QSS cannot express hidden-until-pan-then-fade.
    // `show` false only re-lays the canvas out: a zoom the user did not make shows no scrollbars.
    void revealCanvasScrollbars(bool show = true);
    void scheduleScrollbarHide();
    QScrollBar* canvasScrollBar(Qt::Orientation o) const;

    // QPointer: QWidget::setGraphicsEffect DELETES the previous effect, so a re-install dangles.
    QPointer<QGraphicsOpacityEffect> vScrollOpacity;
    QPointer<QGraphicsOpacityEffect> hScrollOpacity;
    QTimer* scrollbarHideTimer = nullptr;
    bool scrollbarHovered = false;
    QVariantAnimation* barsAnim = nullptr;

    void validateAndApplyFormulas();
    // The rows are veiled for the flight, as the panel and the chat are: the motes ARE the rows.
    QPointer<gui::DisintegrateOverlay> barsSurfaceFlight(const QList<QToolBar*>& bars,
                                                         bool gather, int ms);
    void releaseBarsVeil(const QList<QToolBar*>& bars);
    void refreshStatusHintVisibility();

    // NaN until the cursor really hovers the canvas; the refreshers replay onHovered with these.
    double lastHoverX = std::numeric_limits<double>::quiet_NaN();
    double lastHoverY = std::numeric_limits<double>::quiet_NaN();

   private:
    MainWindow& w;
    Hooks hooks;
  };

}  // namespace stencil::gui
