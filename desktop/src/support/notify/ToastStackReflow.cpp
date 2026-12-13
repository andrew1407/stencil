#include "ToastStack.hpp"
#include "notificationsParts.hpp"
#include <algorithm>
#include <QEasingCurve>
#include <QEvent>
#include <QGraphicsOpacityEffect>
#include <QLabel>
#include <QPointer>
#include <QPropertyAnimation>
#include <QTimer>
#include <QWidget>

namespace stencil::gui {

  ToastStack::ToastStack(QWidget* host) : QObject(host), host(host) {
    if (this->host) this->host->installEventFilter(this);
  }

  void ToastStack::setBottomInset(int px) {
    if (bottomInset == px) return;
    bottomInset = px;
    reflow();
  }

  void ToastStack::setLeftInset(int px) {
    if (leftInset == px) return;
    leftInset = px;
    reflow();
  }

  void ToastStack::setColors(const QColor& normal, const QColor& error) {
    normalBg = normal;
    errorBg = error;
  }

  // Called by its own timer AND by the cap in show(); the flag makes the second a no-op.
  void ToastStack::dismiss(QLabel* toast) {
    if (!toast || toast->property(LEAVING_PROPERTY).toBool()) return;
    toast->setProperty(LEAVING_PROPERTY, true);
    // An entrance still running would fight the leave over the same opacity and geometry.
    for (QPropertyAnimation* a : toast->findChildren<QPropertyAnimation*>()) a->stop();
    entering.remove(toast);   // no longer entering — reflow() must not chase it anymore
    if (QPointer<QWidget> ghost = pouring.take(toast)) {
      ghost->hide();
      ghost->deleteLater();
    }
    auto* fx = qobject_cast<QGraphicsOpacityEffect*>(toast->graphicsEffect());
    if (!fx) {   // no effect to animate (defensive): drop it straight away
      stack.removeAll(QPointer<QLabel>(toast));
      toast->deleteLater();
      QTimer::singleShot(0, this, [this] { reflow(); });
      return;
    }
    const bool dusted = dustToastOut(toast, host, leftInset);
    // Sliding pours it into the free left edge; Transition slides it out there, where the dust flies.
    const bool poured = !dusted && pourToast(toast, host, toast->geometry(), false, leftInset, {});
    if (poured) fx->setOpacity(0.0);   // the picture is the toast now
    const bool edge = !dusted && !poured && slidesToEdge();
    const int outMs = support::motionMs(edge ? TOAST_LEAVE_MS : FADE_OUT_MS);
    auto* fadeOut = new QPropertyAnimation(fx, "opacity", toast);
    fadeOut->setDuration(outMs);
    fadeOut->setStartValue(fx->opacity());
    fadeOut->setEndValue(0.0);
    fadeOut->setEasingCurve(QEasingCurve::InCubic);
    if (!dusted && !poured) {
      auto* dropOut = new QPropertyAnimation(toast, "geometry", toast);
      dropOut->setDuration(outMs);
      dropOut->setStartValue(toast->geometry());
      dropOut->setEndValue(edge ? toastOffEdge(toast->geometry(), leftInset) : toast->geometry().translated(0, SLIDE_PX));
      dropOut->setEasingCurve(QEasingCurve::InCubic);
      dropOut->start(QAbstractAnimation::DeleteWhenStopped);
    }
    QObject::connect(fadeOut, &QPropertyAnimation::finished, this,
                     [this, toast] {
                       stack.removeAll(QPointer<QLabel>(toast));
                       toast->deleteLater();
                       QTimer::singleShot(0, this, [this] { reflow(); });
                     });
    fadeOut->start(QAbstractAnimation::DeleteWhenStopped);
  }

  // Bottom-left (browser parity), newest at the bottom, growing upward.
  void ToastStack::reflow() {
    if (!host) return;
    // A leaving toast is carried by its own geometry animation; holding its slot would leave a gap.
    const auto toasts = liveToasts();
    int y = host->height() - 12 - bottomInset;   // bottom margin, clear of any status bar
    for (int i = toasts.size() - 1; i >= 0; --i) {
      QLabel* t = toasts[i];
      y -= t->height();
      const QRect rest(LEFT_MARGIN + leftInset + (leftInset > 0 ? DOCK_GAP_PX : 0),
                       std::max(8, y), t->width(), t->height());
      auto* rise = t->findChild<QPropertyAnimation*>("toastRise");
      if (rise && rise->state() == QAbstractAnimation::Running) {
        rise->setStartValue(rise->property(EDGE_PROPERTY).toBool() ? toastOffEdge(rest, leftInset) : rest.translated(0, SLIDE_PX));
        rise->setEndValue(rest);
      } else {
        // An entrance cloud grabbed at the OLD box is dragged along by the same delta.
        const QPoint delta = rest.topLeft() - t->geometry().topLeft();
        if (QPointer<DisintegrateOverlay> overlay = entering.value(t)) overlay->retarget(delta);
        t->move(rest.topLeft());
      }
      t->raise();
      y -= STACK_GAP_PX;              // gap between stacked toasts
    }
  }

  bool ToastStack::eventFilter(QObject* watched, QEvent* event) {
    if (watched == host && event->type() == QEvent::Resize) reflow();
    return QObject::eventFilter(watched, event);
  }

  bool ToastStack::makeRoomFor(const QString& text, const QString& sheet, int msec) {
    // Coalesce: an identical standing message just lives longer (browser parity); one dressed before a skin or
    // theme change gives way to the new one.
    for (QLabel* t : liveToasts())
      if (t->property(TEXT_PROPERTY).toString() == text) {
        if (t->styleSheet() != sheet) { dismiss(t); break; }
        if (auto* life = t->findChild<QTimer*>("toastLife")) life->start(msec);
        return true;
      }

    // A repeat landing while the LAST one is leaving finishes that label outright; its
    // dust cloud is a separate overlay and keeps playing.
    for (const QPointer<QLabel>& t : stack) {
      if (!t || !t->property(LEAVING_PROPERTY).toBool()
             || t->property(TEXT_PROPERTY).toString() != text)
        continue;
      QLabel* gone = t.data();   // `t` names a slot of `stack`: after the removal, the next toast
      for (QPropertyAnimation* a : gone->findChildren<QPropertyAnimation*>()) a->stop();
      stack.removeAll(gone);
      gone->deleteLater();
      break;   // text is unique among live toasts, but a stale leaving one is a one-off
    }

    // Cap BEFORE adding; only standing toasts count.
    const QList<QLabel*> live = liveToasts();
    for (int i = 0; i < live.size() + 1 - MAX_VISIBLE && i < live.size(); ++i)
      dismiss(live[i]);
    return false;
  }
}
