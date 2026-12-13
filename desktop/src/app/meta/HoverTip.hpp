#pragma once
#include "coordLatch.hpp"
#include "pageReadout.hpp"

#include <QPoint>
#include <QString>
#include <Qt>
#include <functional>
#include <vector>

class QObject;
class QTimer;
class QWidget;

namespace stencil::core { struct Point; }

namespace stencil::gui {

  class CanvasTooltip;
  class CanvasWidget;
  struct Settings;
  struct TipTable;

  // Browser tooltip.js over the canvas: what the pointer is on (a point, a line, the page) and
  // when its tooltip shows, the wait before it and the key that says it is still the same.
  class HoverTip {
   public:
    struct Hooks {
      QWidget* window = nullptr;   // the timer's parent; its deactivation lets the latch go
      std::function<CanvasWidget*()> canvas;   // null until the window builds it
      std::function<CanvasTooltip*()> tooltip;
      const Settings* settings = nullptr;
      model::PageReadout page;
    };
    // Installs the app-wide watch that feeds `latch` (HoverTipLatch.cpp); the destructor unhooks it.
    explicit HoverTip(Hooks hooks);
    ~HoverTip();
    HoverTip(const HoverTip&) = delete;
    HoverTip& operator=(const HoverTip&) = delete;

    void onHoverDetail(double imageX, double imageY, const QPoint& globalPos,
                       Qt::KeyboardModifiers mods, bool immediate = false);
    // Browser tooltip.js scheduleShow; `immediate` skips the wait outright.
    void scheduleHoverShow(const QString& key, std::function<void()> revealFn, bool immediate);
    void hideHoverTooltip();
    // The pending reveal, shown now (the press that pins the readout cuts its wait short).
    void revealPendingNow();

    QTimer* hoverTooltipTimer = nullptr;
    QString hoverPendingKey;
    QString hoverShownKey;
    std::function<void()> hoverPendingReveal;
    CoordLatch latch;   // Ctrl/⌘ tapped twice: the coordinate tooltip as if the key were held

   private:
    void showPending();   // the reveal the wait was holding
    TipTable lineTable(const std::vector<core::Point>& pts, bool showAll);
    // tooltip.js show: Coordinate | X | Y for one image point on a page of `dims`.
    TipTable pointTable(double px, double py, const core::PageSize& dims);
    // The nearest drawn point within reach, else the line under the pointer (browser findNearestPoint, findLineAt).
    void showPointOrLine(double imageX, double imageY, const QPoint& globalPos, Qt::KeyboardModifiers mods,
                         bool immediate, const core::PageSize& dims);
    bool shownAt(double x, double y);   // a compare view labels only what its edited half shows
    // Whether the readout is pinned at image (x, y): off the picture itself it lets go (browser tooltipHover.js).
    bool latchHolds(double imageX, double imageY);

    Hooks hooks;
    QObject* latchWatch = nullptr;
  };

}  // namespace stencil::gui
