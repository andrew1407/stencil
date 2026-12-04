#pragma once
#include "coordLatch.hpp"

#include <QPoint>
#include <QString>
#include <Qt>
#include <functional>

class QObject;
class QTimer;

namespace stencil::gui {

  class MainWindow;

  // Browser tooltip.js over the canvas: what the pointer is on (a point, a line, the page) and
  // when its tooltip shows, the wait before it and the key that says it is still the same.
  class HoverTip {
   public:
    // Installs the app-wide watch that feeds `latch` (HoverTipLatch.cpp); the destructor unhooks it.
    explicit HoverTip(MainWindow& w);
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
    // Whether the readout is pinned at image (x, y): off the picture itself it lets go (browser tooltipHover.js).
    bool latchHolds(double imageX, double imageY);

    MainWindow& w;
    QObject* latchWatch = nullptr;
  };

}  // namespace stencil::gui
