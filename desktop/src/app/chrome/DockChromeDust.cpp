// The dust flight that rides the panel's extent slide, and the selected-line bar's (its motes, its pour or its
// growth, and its space easing open or shut). Browser twin: ui/motion/control/chatFx.js and
// panel/selectionBarMotion.js; the chat's flight is ChatDockHostPour.cpp.
#include "MainWindow.hpp"
#include "DockChrome.hpp"
#include "SelectionPanel.hpp"
#include "SelectedLineBar.hpp"
#include "../../support/motion/DisintegrateOverlay.hpp"
#include "../../support/control/reveal/modeGhost.hpp"
#include "../../support/genie/GenieGhost.hpp"
#include "../../support/genie/SurfaceCover.hpp"
#include "../../support/uiTimings.hpp"   // cubicBezier

#include <QDockWidget>
#include <QTimer>
#include <QGraphicsOpacityEffect>
#include <QVariantAnimation>
#include <QLayout>
#include <QScrollArea>
#include <QPropertyAnimation>
#include <algorithm>

namespace stencil::gui {

  namespace {
    // Parented to the veil, so an interrupted flight takes the fade with it. Only the
    // selection bar uses it: a surface that SLIDES must hand over at the end instead.
    QPropertyAnimation* fadeVeilUp(QGraphicsOpacityEffect* veil, int ms) {
      auto* fade = new QPropertyAnimation(veil, "opacity", veil);
      holdFadeKeys(fade, ms);
      fade->start(QAbstractAnimation::DeleteWhenStopped);
      return fade;
    }
    // Transition's grow of the selected-line bar from 78%, eased in and out so it is seen, and its quicker shrink to
    // 86% (browser selectionBarMotion.js GROW / SHRINK).
    constexpr int BAR_GROW_MS = 460, BAR_SHRINK_MS = 180;
    constexpr double BAR_GROW_FROM = 0.78, BAR_SHRINK_TO = 0.86;
  }  // namespace

  // The points panel's flight: photographed at its OPEN width whichever way the slide runs; the veil hides the real panel, so the motes ARE the panel.
  QPointer<gui::DisintegrateOverlay> DockChrome::panelSurfaceFlight(bool shouldGather, int ms, int full) {
    if (!hooks.selPanel()) return nullptr;
    // Hosted by the editor shell, as every editor surface's dust is: the motes vanish under a
    // docked chat instead of crossing it (browser surfaces.js belowChat).
    QWidget* dustHost = hooks.editor();
    if (!dustHost || !support::isDustMotionOk()) return nullptr;
    hooks.selPanel()->setFixedWidth(full);
    if (QLayout* l = hooks.editor()->layout()) l->activate();   // the grab must see the open panel, not the rail
    // Children only, on a clear sheet: the page under the hugging card is no part of the panel.
    const qreal dpr = hooks.selPanel()->devicePixelRatioF();
    const QRect card = panelCard();   // Neon's light traced the column's height: only the card flies (user report)
    QPixmap snap(card.size() * dpr);
    snap.setDevicePixelRatio(dpr); snap.fill(Qt::transparent);
    hooks.selPanel()->render(&snap, QPoint(), QRegion(card), QWidget::DrawChildren);
    const QRect picture(hooks.selPanel()->mapTo(dustHost, card.topLeft()), card.size());
    const Qt::DockWidgetArea area = hooks.editor()->dockWidgetArea(hooks.selPanel()) == Qt::LeftDockWidgetArea
                                        ? Qt::LeftDockWidgetArea : Qt::RightDockWidgetArea;
    QPointer<gui::DisintegrateOverlay> fx = gui::DisintegrateOverlay::overSurface(
        snap, picture, dustHost, dockAwayPoint(picture, area, hooks.chatDockHost->chatStandsAt(area) ? 0.0 : 1.2), shouldGather, ms,
        hooks.selPanel()->palette().color(QPalette::WindowText));
    if (fx) {
      fx->setFollow(hooks.selPanel());   // the rows folding beside it move the dock mid-flight: the picture rides along
      if (shouldGather && !fsBefore.isNull()) { panelCover = support::genie::besideCover(hooks.editor(), hooks.scroll(), area, fsBefore); fx->raise(); }
      else panelVeil = gui::veilBehindDust(hooks.selPanel());
      // Fullscreen opens its space at once, so nothing slides under the motes: handed back the instant they are gone,
      // where the slide's end came a beat later and drew the old canvas between (user report).
      const QPointer<QObject> cover(panelCover.data());
      if (cover) QObject::connect(fx, &QObject::destroyed, &w, [this, cover] { if (cover && cover == panelCover.data()) releasePanelVeil(); });
    }
    return fx;
  }

  // Where the bar's motes land. `isClosing` predicts imageInfoBar's post-close position — dustSelectedLineBarOut() runs before the dock hides.
  QPoint DockChrome::selectedLineBarDustPoint(const QRect& barPicture, bool isClosing) {
    if (hooks.tools->imageInfoBar && hooks.tools->imageInfoBar->isVisible()) {
      const QRect infoRect(hooks.tools->imageInfoBar->mapTo(hooks.editor(), QPoint(0, 0)), hooks.tools->imageInfoBar->size());
      if (infoRect.width() >= 8 && infoRect.height() >= 8) {
        const int dockTop = hooks.selectedLineDock() ? hooks.selectedLineDock()->mapTo(hooks.editor(), QPoint(0, 0)).y()
                                              : barPicture.top();
        const int y = isClosing ? dockTop + infoRect.height() : infoRect.bottom();
        return QPoint(barPicture.center().x(), y);
      }
    }
    return dockAwayPoint(barPicture, Qt::BottomDockWidgetArea);
  }

  // The cloud's point (editor-local) as the small global strip a pour narrows to.
  QRect DockChrome::barHome(const QPoint& p) const {
    return support::genie::originStrip(hooks.editor()->mapToGlobal(p));
  }

  // The dock's height runs from nothing to its own, or back, the editor following (user report: it jumped by the
  // bar's height at once); a run cut short is picked up where it stands. Shut, the dock hides and the bar is unveiled.
  void DockChrome::slideSelectedLineSlot(bool open) {
    QDockWidget* dock = hooks.selectedLineDock();
    if (!dock) return;
    const int from = dock->height();
    if (barSlot) barSlot->stop();
    const auto release = [dock] { dock->setMinimumHeight(0); dock->setMaximumHeight(QWIDGETSIZE_MAX); };
    const auto shut = [this, dock, release] {
      dock->setVisible(false);
      setInfoGap(true);
      release();
      if (hooks.selectedLineBar()) hooks.selectedLineBar()->setGraphicsEffect(nullptr);
    };
    if (support::motionReduced()) {
      barSlot = nullptr;
      barSlotClosing = false;
      open ? dock->setFixedHeight(selectedLineFit()) : shut();
      return;
    }
    // Closing, its picture leaves and the bar is veiled at once, by a veil of its own: a landing entrance drops only its.
    if (!open && hooks.selectedLineBar()) gui::veilBehindDust(hooks.selectedLineBar());
    auto* run = new QVariantAnimation(dock);
    run->setStartValue(open ? (barSlotClosing ? from : 0) : from);
    run->setEndValue(open ? selectedLineFit() : 0);
    run->setDuration(support::motionMs(SELECTED_BAR_SLOT_MS));
    run->setEasingCurve(support::cubicBezier(0.22, 0.61, 0.36, 1));   // browser selectionBarMotion.js slot
    QObject::connect(run, &QVariantAnimation::valueChanged, dock, [dock](const QVariant& v) { dock->setFixedHeight(v.toInt()); });
    QObject::connect(run, &QVariantAnimation::finished, dock, [this, dock, run, open, shut] {
      if (barSlot != run) return;
      barSlotClosing = false;
      if (!open) shut();
      else QTimer::singleShot(0, dock, [this] { fitSelectedLineDock(); });   // held at the bar's height
    });
    barSlot = run;
    barSlotClosing = !open;
    dock->setFixedHeight(run->startValue().toInt());
    if (QLayout* l = hooks.editor()->layout()) l->activate();   // the first painted frame already stands at the start
    run->start(QAbstractAnimation::DeleteWhenStopped);
  }

  // Entrance (browser panel/selectionBarMotion.js barIn). Call AFTER setVisible(true) + layout()->activate(), so the grab sees the populated bar.
  void DockChrome::dustSelectedLineBarIn() {
    if (!hooks.selectedLineBar()) return;
    const QPixmap snap = hooks.selectedLineBar()->grab();
    const QRect picture(hooks.selectedLineBar()->mapTo(hooks.editor(), QPoint(0, 0)), hooks.selectedLineBar()->size());
    if (!support::isDustMotionOk()) {
      // Sliding pours its picture out of the cloud's point; Transition grows it in the slot; the bar veiled meanwhile.
      QGraphicsOpacityEffect* veil = gui::veilBehindDust(hooks.selectedLineBar());
      const auto unveil = gui::liftVeil(hooks.selectedLineBar(), veil);
      const bool flew = support::isSlideMotionOk()
          ? support::genie::fly(&w, snap, QRect(hooks.editor()->mapToGlobal(picture.topLeft()), picture.size()),
                                barHome(selectedLineBarDustPoint(picture, false)), true, /*asWindow=*/false, unveil)
          : playGrowGhost(hooks.editor(), snap, picture, /*in=*/true, BAR_GROW_MS, BAR_GROW_FROM,
                          support::cubicBezier(0.37, 0, 0.63, 1), unveil);
      if (!flew) unveil();
      return;
    }
    auto* fx = gui::DisintegrateOverlay::overSurface(
        snap, picture, hooks.editor(), selectedLineBarDustPoint(picture, /*isClosing=*/false), /*gather=*/true, 0,
        w.palette().color(QPalette::WindowText));
    if (!fx) return;
    // The veil hides the real bar for the gather; released once landed.
    QGraphicsOpacityEffect* veil = gui::veilBehindDust(hooks.selectedLineBar());
    auto* fade = fadeVeilUp(veil, gui::DisintegrateOverlay::SURFACE_IN_MS);
    QObject::connect(fade, &QPropertyAnimation::finished, &w, gui::liftVeil(hooks.selectedLineBar(), veil));
  }

  // Exit (surfaceOut). Call BEFORE setVisible(false), so the snapshot still shows the real bar.
  void DockChrome::dustSelectedLineBarOut() {
    if (!hooks.selectedLineBar()) return;
    const QPixmap snap = hooks.selectedLineBar()->grab();
    const QRect picture(hooks.selectedLineBar()->mapTo(hooks.editor(), QPoint(0, 0)), hooks.selectedLineBar()->size());
    if (!support::isDustMotionOk()) {
      // Sliding pours the picture back into the cloud's point; Transition shrinks it, quicker than it grew (user report).
      if (support::isSlideMotionOk())
        support::genie::fly(&w, snap, QRect(hooks.editor()->mapToGlobal(picture.topLeft()), picture.size()),
                            barHome(selectedLineBarDustPoint(picture, true)), false, /*asWindow=*/false, {});
      else
        playGrowGhost(hooks.editor(), snap, picture, /*in=*/false, BAR_SHRINK_MS, BAR_SHRINK_TO, support::cubicBezier(0.4, 0, 1, 1));
      return;
    }
    gui::DisintegrateOverlay::overSurface(
        snap, picture, hooks.editor(), selectedLineBarDustPoint(picture, /*isClosing=*/true), /*gather=*/false, 0,
        w.palette().color(QPalette::WindowText));
  }
}  // namespace stencil::gui
