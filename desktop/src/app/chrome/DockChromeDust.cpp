// The dust flights that ride the chat and panel extent slides, and the selected-line bar's; the chat's extent
// and space pins the slides drive, and the page gap they carry. Browser twin: ui/chat/panel/openState.js and
// ui/motion/control/chatFx.js for the flights.
#include "MainWindow.hpp"
#include "DockChrome.hpp"
#include "../../support/theme/faceSwap.hpp"
#include "SelectionPanel.hpp"
#include "SelectedLineBar.hpp"
#include "../../support/motion/DisintegrateOverlay.hpp"
#include "../../support/control/reveal/modeGhost.hpp"
#include "../../support/genie/GenieGhost.hpp"
#include "../../support/genie/SurfaceCover.hpp"
#include "../../support/uiTimings.hpp"   // cubicBezier
#include "ChatDock.hpp"
#include "theme.hpp"   // CHAT_PAGE_GAP_PX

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

  QPointer<gui::DisintegrateOverlay> DockChrome::chatSurfaceFlight(
      Qt::DockWidgetArea area, bool shouldGather, int ms, const std::function<void(int)>& pin, int full) {
    if (!w.chatDock) return nullptr;
    QWidget* dustHost = w.chatDock->window();
    if (!dustHost || !support::isDustMotionOk()) return nullptr;
    pin(full);
    // A dock is placed by the WINDOW's layout: without this the picture was measured at the
    // hidden dock's stale geometry, and the motes assembled a whole chat below where it lands.
    if (QLayout* l = w.layout()) l->activate();
    const QPixmap snap = w.chatDock->grab();
    const QRect picture(w.chatDock->mapTo(dustHost, QPoint(0, 0)), w.chatDock->size());
    pin(shouldGather ? 0 : full);   // gather starts empty; a scatter leaves from the settled size
    QPointer<gui::DisintegrateOverlay> fx = gui::DisintegrateOverlay::overSurface(
        snap, picture, dustHost, dockAwayPoint(picture, area), shouldGather, ms, w.chatDock->palette().color(QPalette::WindowText));
    // The dock stays veiled for the WHOLE flight and stopChatAnim hands over at its end: it still slides while
    // the motes settle, and an early reveal showed the panel's text twice, one copy off the other.
    if (fx) {
      if (shouldGather && !fsBefore.isNull()) { chatCover = support::genie::besideCover(&w, w.scroll, area, fsBefore); fx->raise(); }
      else chatVeil = gui::veilBehindDust(w.chatDock);
      // At the overlay's own end, never the slide's, and its own veil only: a move's leaving cloud unveiled the arriving chat.
      const QPointer<QObject> mine(chatCover ? static_cast<QObject*>(chatCover.data()) : chatVeil.data());
      QObject::connect(fx, &QObject::destroyed, w.chatDock, [this, mine] {
        if (mine && (mine == chatCover.data() || mine == chatVeil.data())) dropChatVeil();
      });
    }
    return fx;
  }

  // The points panel's flight: photographed at its OPEN width whichever way the slide runs; the veil hides the real panel, so the motes ARE the panel.
  QPointer<gui::DisintegrateOverlay> DockChrome::panelSurfaceFlight(bool shouldGather, int ms, int full) {
    if (!w.selPanel) return nullptr;
    // Hosted by the editor shell, as every editor surface's dust is: the motes vanish under a
    // docked chat instead of crossing it (browser surfaces.js belowChat).
    QWidget* dustHost = w.editor;
    if (!dustHost || !support::isDustMotionOk()) return nullptr;
    w.selPanel->setFixedWidth(full);
    if (QLayout* l = w.editor->layout()) l->activate();   // the grab must see the open panel, not the rail
    // Children only, on a clear sheet: the page under the hugging card is no part of the panel.
    const qreal dpr = w.selPanel->devicePixelRatioF();
    const QRect card = panelCard();   // Neon's light traced the column's height: only the card flies (user report)
    QPixmap snap(card.size() * dpr);
    snap.setDevicePixelRatio(dpr); snap.fill(Qt::transparent);
    w.selPanel->render(&snap, QPoint(), QRegion(card), QWidget::DrawChildren);
    const QRect picture(w.selPanel->mapTo(dustHost, card.topLeft()), card.size());
    const Qt::DockWidgetArea area = w.editor->dockWidgetArea(w.selPanel) == Qt::LeftDockWidgetArea
                                        ? Qt::LeftDockWidgetArea : Qt::RightDockWidgetArea;
    QPointer<gui::DisintegrateOverlay> fx = gui::DisintegrateOverlay::overSurface(
        snap, picture, dustHost, dockAwayPoint(picture, area, chatStandsAt(area) ? 0.0 : 1.2), shouldGather, ms,
        w.selPanel->palette().color(QPalette::WindowText));
    if (fx) {
      fx->setFollow(w.selPanel);   // the rows folding beside it move the dock mid-flight: the picture rides along
      if (shouldGather && !fsBefore.isNull()) { panelCover = support::genie::besideCover(w.editor, w.scroll, area, fsBefore); fx->raise(); }
      else panelVeil = gui::veilBehindDust(w.selPanel);
      // Fullscreen opens its space at once, so nothing slides under the motes: handed back the instant they are gone,
      // where the slide's end came a beat later and drew the old canvas between (user report).
      const QPointer<QObject> cover(panelCover.data());
      if (cover) QObject::connect(fx, &QObject::destroyed, &w, [this, cover] { if (cover && cover == panelCover.data()) releasePanelVeil(); });
    }
    return fx;
  }

  // Where the bar's motes land. `isClosing` predicts imageInfoBar's post-close position — dustSelectedLineBarOut() runs before the dock hides.
  QPoint DockChrome::selectedLineBarDustPoint(const QRect& barPicture, bool isClosing) {
    if (w.tools.imageInfoBar && w.tools.imageInfoBar->isVisible()) {
      const QRect infoRect(w.tools.imageInfoBar->mapTo(w.editor, QPoint(0, 0)), w.tools.imageInfoBar->size());
      if (infoRect.width() >= 8 && infoRect.height() >= 8) {
        const int dockTop = w.selectedLineDock ? w.selectedLineDock->mapTo(w.editor, QPoint(0, 0)).y()
                                              : barPicture.top();
        const int y = isClosing ? dockTop + infoRect.height() : infoRect.bottom();
        return QPoint(barPicture.center().x(), y);
      }
    }
    return dockAwayPoint(barPicture, Qt::BottomDockWidgetArea);
  }

  // The cloud's point (editor-local) as the small global strip a pour narrows to.
  QRect DockChrome::barHome(const QPoint& p) const {
    return support::genie::originStrip(w.editor->mapToGlobal(p));
  }

  // The dock's height runs from nothing to its own, or back, the editor following (user report: it jumped by the
  // bar's height at once); a run cut short is picked up where it stands. Shut, the dock hides and the bar is unveiled.
  void DockChrome::slideSelectedLineSlot(bool open) {
    QDockWidget* dock = w.selectedLineDock;
    if (!dock) return;
    const int from = dock->height();
    if (barSlot) barSlot->stop();
    const auto release = [dock] { dock->setMinimumHeight(0); dock->setMaximumHeight(QWIDGETSIZE_MAX); };
    const auto shut = [this, dock, release] {
      dock->setVisible(false);
      setInfoGap(true);
      release();
      if (w.selectedLineBar) w.selectedLineBar->setGraphicsEffect(nullptr);
    };
    if (support::motionReduced()) {
      barSlot = nullptr;
      barSlotClosing = false;
      open ? dock->setFixedHeight(selectedLineFit()) : shut();
      return;
    }
    // Closing, its picture leaves and the bar is veiled at once, by a veil of its own: a landing entrance drops only its.
    if (!open && w.selectedLineBar) gui::veilBehindDust(w.selectedLineBar);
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
    if (QLayout* l = w.editor->layout()) l->activate();   // the first painted frame already stands at the start
    run->start(QAbstractAnimation::DeleteWhenStopped);
  }

  // Entrance (browser panel/selectionBarMotion.js barIn). Call AFTER setVisible(true) + layout()->activate(), so the grab sees the populated bar.
  void DockChrome::dustSelectedLineBarIn() {
    if (!w.selectedLineBar) return;
    const QPixmap snap = w.selectedLineBar->grab();
    const QRect picture(w.selectedLineBar->mapTo(w.editor, QPoint(0, 0)), w.selectedLineBar->size());
    if (!support::isDustMotionOk()) {
      // Sliding pours its picture out of the cloud's point; Transition grows it in the slot; the bar veiled meanwhile.
      QGraphicsOpacityEffect* veil = gui::veilBehindDust(w.selectedLineBar);
      const auto unveil = gui::liftVeil(w.selectedLineBar, veil);
      const bool flew = support::isSlideMotionOk()
          ? support::genie::fly(&w, snap, QRect(w.editor->mapToGlobal(picture.topLeft()), picture.size()),
                                barHome(selectedLineBarDustPoint(picture, false)), true, /*asWindow=*/false, unveil)
          : playGrowGhost(w.editor, snap, picture, /*in=*/true, BAR_GROW_MS, BAR_GROW_FROM,
                          support::cubicBezier(0.37, 0, 0.63, 1), unveil);
      if (!flew) unveil();
      return;
    }
    auto* fx = gui::DisintegrateOverlay::overSurface(
        snap, picture, w.editor, selectedLineBarDustPoint(picture, /*isClosing=*/false), /*gather=*/true, 0,
        w.palette().color(QPalette::WindowText));
    if (!fx) return;
    // The veil hides the real bar for the gather; released once landed.
    QGraphicsOpacityEffect* veil = gui::veilBehindDust(w.selectedLineBar);
    auto* fade = fadeVeilUp(veil, gui::DisintegrateOverlay::SURFACE_IN_MS);
    QObject::connect(fade, &QPropertyAnimation::finished, &w, gui::liftVeil(w.selectedLineBar, veil));
  }

  // Exit (surfaceOut). Call BEFORE setVisible(false), so the snapshot still shows the real bar.
  void DockChrome::dustSelectedLineBarOut() {
    if (!w.selectedLineBar) return;
    const QPixmap snap = w.selectedLineBar->grab();
    const QRect picture(w.selectedLineBar->mapTo(w.editor, QPoint(0, 0)), w.selectedLineBar->size());
    if (!support::isDustMotionOk()) {
      // Sliding pours the picture back into the cloud's point; Transition shrinks it, quicker than it grew (user report).
      if (support::isSlideMotionOk())
        support::genie::fly(&w, snap, QRect(w.editor->mapToGlobal(picture.topLeft()), picture.size()),
                            barHome(selectedLineBarDustPoint(picture, true)), false, /*asWindow=*/false, {});
      else
        playGrowGhost(w.editor, snap, picture, /*in=*/false, BAR_SHRINK_MS, BAR_SHRINK_TO, support::cubicBezier(0.4, 0, 1, 1));
      return;
    }
    gui::DisintegrateOverlay::overSurface(
        snap, picture, w.editor, selectedLineBarDustPoint(picture, /*isClosing=*/true), /*gather=*/false, 0,
        w.palette().color(QPalette::WindowText));
  }

  std::function<void(int)> DockChrome::chatExtentPin(bool isHorizontal) {
    return [this, isHorizontal](int v) {
      if (isHorizontal) w.chatDock->setFixedWidth(v);
      else w.chatDock->setFixedHeight(v);
    };
  }

  std::function<void(int)> DockChrome::chatSpacePin(Qt::DockWidgetArea area) {
    const auto pin = chatExtentPin(area != Qt::TopDockWidgetArea && area != Qt::BottomDockWidgetArea);
    return [this, pin](int space) { pin(chatGapless ? space : std::max(0, space - pageGap())); };
  }

  // The window's own separator, 0 while a covered chat slide carries the page gap in its extent (shell.qss
  // [chatGapless]): the space opens from 0 and shuts to 0 with no 10 px snap, as the browser's one padding.
  void DockChrome::setChatGapless(bool isOn) {
    if (chatGapless == isOn) return;
    chatGapless = isOn;
    w.setProperty("chatGapless", isOn);
    gui::repolish(&w, /*styleChange=*/true);   // QMainWindow re-reads its separator extent
  }
}  // namespace stencil::gui
