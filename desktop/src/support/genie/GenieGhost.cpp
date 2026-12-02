#include "GenieGhost.hpp"
#include "neonFrame.hpp"

#include "../vsync/FramePulse.hpp"
#include "../vsync/PaintCost.hpp"
#include "../motionPrefs.hpp"

#include <QElapsedTimer>
#include <QGuiApplication>
#include <QTimer>
#include <QWindow>
#include <QPainter>
#include <QPaintEvent>

#include <algorithm>

#if defined(Q_OS_MACOS)
#include <dlfcn.h>
#endif
#include <cmath>

namespace stencil::support::genie {

  namespace {
    // AppKit fades a newly ordered window in by itself (a tooltip-type window too): the dialog went at once and its
    // ghost faded in over it, a blink at every close (user report). The ghost is the motion, so its window shows at
    // once — NSWindowAnimationBehaviorNone, through the Objective-C runtime looked up at run time, so the many
    // targets that build this file link nothing more (support/modal/modalDismissMac.mm does it for dialogs).
    void showWithoutFade(QWidget* window) {
#if defined(Q_OS_MACOS)
      if (QGuiApplication::platformName() != QLatin1String("cocoa") || !window->windowHandle()) return;
      using Id = void*;
      using Sel = void*;
      static const auto selector = reinterpret_cast<Sel (*)(const char*)>(dlsym(RTLD_DEFAULT, "sel_registerName"));
      static void* const send = dlsym(RTLD_DEFAULT, "objc_msgSend");
      if (!selector || !send) return;
      const Id view = reinterpret_cast<Id>(window->windowHandle()->winId());
      const Id ns = reinterpret_cast<Id (*)(Id, Sel)>(send)(view, selector("window"));
      constexpr long NS_WINDOW_ANIMATION_BEHAVIOR_NONE = 2;
      if (ns) reinterpret_cast<void (*)(Id, Sel, long)>(send)(ns, selector("setAnimationBehavior:"), NS_WINDOW_ANIMATION_BEHAVIOR_NONE);
#else
      (void)window;
#endif
    }
  }  // namespace

  GenieGhost::GenieGhost(QWidget* parent, QPixmap shot, const QRect& win, const QRect& icon, Side side)
      : QWidget(parent), neon(isNeonMotion()), shot(std::move(shot)), win(win), icon(icon), side(side) {
    if (neon) { look = neonLook(particleAccent(), 10.0, isParticleDark()); buffers = std::make_shared<light::Buffers>(); }
    setObjectName(QStringLiteral("stencilModalGenie"));
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    place();
  }

  void GenieGhost::setProgress(double p) {
    if (neon) { progress = p; update(); return; }
    warpInto(strips, QRectF(win), QRectF(icon), side, p);
    mergeStrips(strips, drawn);
    if (isTransposing()) transposeInto(drawn, drawnT);
    const QRegion now = footprint();
    update((now | painted).translated(-geometry().topLeft()));
    painted = now;
  }

  void GenieGhost::paintEvent(QPaintEvent* e) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    const QPointF origin = geometry().topLeft();
    if (neon) {
      painter.translate(-origin);
      paintNeon(painter, shot, QRectF(win), QRectF(icon), side, progress, *look, *buffers);
      return;
    }
    if (!isTransposing()) { drawStrips(painter, shot, drawn, origin, QRectF(e->rect())); return; }
    if (shotT.isNull()) shotT = transposed(shot.toImage());
    drawStripsAcross(painter, shotT, drawnT, origin, e->region(), devicePixelRatioF(), &scratch);
  }

  QRegion GenieGhost::footprint() const {
    QRegion out;
    for (qsizetype k = 0; k < strips.size(); k += DAMAGE_STRIPS) {
      QRectF box;
      for (qsizetype j = k; j < std::min(strips.size(), k + DAMAGE_STRIPS); ++j) box |= strips[j].target;
      if (!box.isEmpty()) out += box.toAlignedRect().adjusted(-1, -1, 1, 1);
    }
    return out;
  }

  int windowFlightMs(bool isOpening) {
    if (!isOpening) return CLOSE_MS;
    return isNeonMotion() ? int(std::lround(OPEN_MS * NEON_MODAL_OPEN_PACE)) : OPEN_MS;
  }

  void runGhost(GenieGhost* ghost, bool isOpening, int ms, std::function<void()> done) {
    const QEasingCurve ease = flightEase(isOpening);
    const int span = std::max(1, motionMs(ms));
    QElapsedTimer clock;
    clock.start();
    FramePulse::instance().join(ghost, [ghost, clock, span, ease, isOpening, done = std::move(done)] {
      const double t = std::min(1.0, static_cast<double>(clock.nsecsElapsed()) / 1e6 / span);
      const double k = ease.valueForProgress(t);
      ghost->setProgress(isOpening ? 1.0 - k : k);
      if (t < 1.0) return true;
      if (done) done();
      // Held a beat past its landing: the window it unveils shows on the window server's next frame, and a ghost
      // gone the same turn left a frame with neither (a modal's opening blinked; user report).
      QTimer::singleShot(LANDING_HOLD_MS, ghost, [ghost] { ghost->hide(); ghost->deleteLater(); });
      return false;
    }, FramePulse::LATE);
  }

  bool fly(QWidget* host, const QPixmap& shot, const QRect& winGlobal, const QRect& iconGlobal,
           bool isOpening, bool asWindow, std::function<void()> done, std::optional<int> ms, QPointer<QWidget>* flown,
           const QRect& clipGlobal) {
    if (!host || shot.isNull() || !winGlobal.isValid()) return false;
    const QRect sinkGlobal = sinkOf(QRectF(iconGlobal)).toAlignedRect();
    const Side side = sideOf(QRectF(winGlobal), QRectF(sinkGlobal));
    const QPoint off = asWindow ? QPoint() : host->mapFromGlobal(QPoint(0, 0));
    auto* ghost = new GenieGhost(host, shot, winGlobal.translated(off), sinkGlobal.translated(off), side);
    if (asWindow) {
      ghost->setWindowFlags(Qt::ToolTip | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint
                                 | Qt::WindowTransparentForInput | Qt::WindowDoesNotAcceptFocus
                                 | Qt::NoDropShadowWindowHint);
      ghost->setAttribute(Qt::WA_ShowWithoutActivating, true);
      ghost->setAttribute(Qt::WA_TranslucentBackground, true);
      ghost->place();
      (void)ghost->winId();   // the native window, made now so its animation is set before it is ordered in
      showWithoutFade(ghost);
    }
    // `clipGlobal`: the flight never paints outside it — a canvas's arrival stays in its view (browser playGenie clip).
    if (!asWindow && clipGlobal.isValid()) ghost->setMask(QRegion(clipGlobal.translated(off).translated(-ghost->pos())));
    ghost->setProgress(isOpening ? 1.0 : 0.0);
    // A big Neon window repaints all of itself each frame: half rate once its paints outrun the frame, not an uneven
    // full one (a modal's opening judders otherwise; user report).
    if (ghost->isNeon() && ghost->width() * ghost->height() > NEON_HALF_RATE_PX) new PaintCost(ghost->window(), ghost);
    ghost->raise();
    ghost->show();
    // Painted now: a closing dialog unmaps this turn, and one deferred frame blinks. Never an opening child's:
    // that flush would also show the layout its caller measured in and is about to put back.
    if (asWindow || !isOpening) ghost->repaint();

    runGhost(ghost, isOpening, ms.value_or(isOpening ? OPEN_MS : CLOSE_MS), std::move(done));
    if (flown) *flown = ghost;
    return true;
  }

}  // namespace stencil::support::genie
