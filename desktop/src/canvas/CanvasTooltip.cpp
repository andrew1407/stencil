#include "CanvasTooltip.hpp"
#include "skinPrefs.hpp"
#include "../support/motion/DisintegrateOverlay.hpp"
#include "AppTooltip.hpp"
#include "../support/tip/tipFlight.hpp"
#include "../support/motionPrefs.hpp"
#include "../support/menu/popupSlide.hpp"
#include <QApplication>
#include <QCursor>
#include <QScreen>
#include <QPainter>
#include <QVariantAnimation>

namespace stencil::gui {

  namespace {
    // Fade fallback; the dust flights ride the shared tip clock (DisintegrateOverlay.hpp
    // TOOLTIP_DUST_IN_MS/TOOLTIP_DUST_OUT_MS/DUST_HOLD), same as AppTooltip's.
    constexpr int FADE_MS = TOOLTIP_FADE_MS;
    constexpr int SCREEN_EDGE_PX = 10;   // tooltip.js position(): never nearer a screen edge
  }

  CanvasTooltip::CanvasTooltip(QWidget* parent) : QFrame(parent) {
    // No system shadow: the window is the box with its own shadow or light round it, and macOS traced a second rim inside.
    setWindowFlags(Qt::ToolTip | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
    setAttribute(Qt::WA_ShowWithoutActivating);
    setObjectName("canvasTooltip");
    setProperty(TIP_WINDOW_PROPERTY, true);
    setAttribute(Qt::WA_TranslucentBackground);   // the box's own corners and shadow, painted
    look = tipLookNow(support::skinDark());
    hide();

    fade = new QVariantAnimation(this);
    fade->setDuration(FADE_MS);
    connect(fade, &QVariantAnimation::valueChanged, this,
            [this](const QVariant& v) { setWindowOpacity(v.toDouble()); });
    connect(fade, &QVariantAnimation::finished, this, [this] {
      if (closing) { closing = false; QFrame::hide(); }
    });
  }

  void CanvasTooltip::setTable(const TipTable& next) {
    if (next.rows.isEmpty()) {
      hideTip();
      return;
    }
    // Every point of a long line is asked for under Shift: the window stays within the screen under the pointer.
    TipTable fit = fitTipRows(next, look, roomPx());
    if (fit == table && !lay.cols.isEmpty()) return;   // a move over the same target repaints nothing
    table = std::move(fit);
    relayout();
  }

  int CanvasTooltip::roomPx() {
    const QScreen* under = QGuiApplication::screenAt(QCursor::pos());
    return (under ? under : QGuiApplication::primaryScreen())->availableGeometry().height() - 2 * SCREEN_EDGE_PX;
  }

  qsizetype CanvasTooltip::rowsRoom(const TipTable& frame) const { return tipRowsRoom(frame, look, roomPx()); }

  void CanvasTooltip::restyle() {
    look = tipLookNow(support::skinDark());
    if (!table.rows.isEmpty()) relayout();
  }

  void CanvasTooltip::relayout() {
    lay = layoutTipTable(table, look);
    setFixedSize(lay.size());
    setProperty(support::PAINTED_BOX_PROPERTY, lay.box);
    update();
  }

  void CanvasTooltip::paintEvent(QPaintEvent*) {
    if (table.rows.isEmpty()) return;
    QPainter p(this);
    paintTipLight(p, lay.box, /*over=*/false);
    paintTipTable(p, lay, table, look);
    paintTipLight(p, lay.box, /*over=*/true);
  }

  bool CanvasTooltip::dust(bool shouldGather) {
    // Not window(): this widget's OWN Qt::ToolTip flag makes it a top-level in its own
    // right, so that would just return itself. The real host is the app window above it.
    QWidget* host = parentWidget() ? parentWidget()->window() : nullptr;
    return flyTipDust(this, host, lastCursor, shouldGather,
                      shouldGather ? TOOLTIP_DUST_IN_MS : TOOLTIP_DUST_OUT_MS, /*escapeHost=*/true)
           != nullptr;
  }

  // Port of tooltip.js position(): cursor + 15, flip when it would overflow the
  // screen, clamp to a 10 px minimum.
  void CanvasTooltip::showAt(const QPoint& globalCursor) {
    lastCursor = globalCursor;
    // Mid-entrance it stays where the flight aims: moved under it, it jumped as it landed (browser tooltip.js).
    if (isVisible() && !closing && !moveHold.hasExpired()) return;
    const QScreen* screen = QGuiApplication::screenAt(globalCursor);
    const QRect scr = (screen ? screen : QGuiApplication::primaryScreen())->availableGeometry();
    // The box is what stands by the pointer; its shadow's room lies round it.
    const QSize box = lay.box.size();
    int left = globalCursor.x() + 15;
    int top = globalCursor.y() + 15;
    if (left + box.width() > scr.right()) left = globalCursor.x() - box.width() - 15;
    if (top + box.height() > scr.bottom()) top = globalCursor.y() - box.height() - 15;
    if (left < scr.left() + SCREEN_EDGE_PX) left = scr.left() + SCREEN_EDGE_PX;
    if (top < scr.top() + SCREEN_EDGE_PX) top = scr.top() + SCREEN_EDGE_PX;
    move(left - lay.box.left(), top - lay.box.top());

    // An entrance only on hidden → visible (a follow is a bare move); mid fade-out counts as hidden, or the
    // fade's end would hide the tip just re-shown.
    const bool wasHidden = !isVisible() || closing;
    if (wasHidden) {
      closing = false;
      fade->stop();
      setWindowOpacity(support::motionReduced() ? 1.0 : 0.0);
    }
    show();
    raise();
    if (!wasHidden || support::motionReduced()) return;

    if (dust(true)) {
      holdFadeKeys(fade, TOOLTIP_DUST_IN_MS);
      moveHold.setRemainingTime(support::motionMs(TOOLTIP_DUST_IN_MS));
    } else if (support::isSlideMotionOk()) {
      setWindowOpacity(1.0);   // Sliding: poured out of the pointer (browser tooltip.js tipFallbackIn)
      support::slidePopupIn(*this, lastCursor, support::tipSlideInMs());
      moveHold.setRemainingTime(support::motionMs(support::tipSlideInMs()));
      return;
    } else if (support::growTipAt(*this, lastCursor)) {
      moveHold.setRemainingTime(support::motionMs(support::tipGrowMs()));
      return;   // Transition: it grows out of the pointer, and shows itself as the picture lands
    } else {
      fade->setKeyValues({});
      fade->setDuration(support::motionMs(FADE_MS));
      fade->setKeyValueAt(0.0, 0.0);
      fade->setKeyValueAt(1.0, 1.0);
    }
    fade->start();
  }

  void CanvasTooltip::hideTip() {
    if (!isVisible() || closing) return;   // mid hand-over: a re-dismiss would dust the fading tip again
    fade->stop();
    if (support::motionReduced()) { closing = false; QFrame::hide(); return; }
    // Photographed and dusted while still on screen — the cloud is what the tip
    // leaves behind, so it hands over in one beat rather than blinking out.
    const bool wasDusted = dust(false);
    const bool wasPoured = !wasDusted && support::isSlideMotionOk()
                        && support::slidePopupOut(*this, parentWidget(), lastCursor, support::tipSlideOutMs());
    if (wasPoured || (!wasDusted && support::shrinkTipAt(*this, lastCursor))) { closing = false; QFrame::hide(); return; }
    closing = true;
    fade->setKeyValues({});
    fade->setDuration(support::motionMs(wasDusted ? gui::TOOLTIP_HAND_OVER_MS : FADE_MS));
    fade->setKeyValueAt(0.0, windowOpacity());
    fade->setKeyValueAt(1.0, 0.0);
    fade->start();
  }

}
