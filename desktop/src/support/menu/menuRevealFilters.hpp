#pragma once
// The three event filters behind a revealed menu: the reveal itself (grab, dust, fade), the guard
// that keeps a submenu from closing under the pointer, and the flight a menu takes from its anchor.
// Private to the menuReveal TUs.
#include "popupSlide.hpp"
#include "menuRevealDust.hpp"

#include <QAbstractAnimation>
#include <QAction>
#include <QCursor>
#include <QEvent>
#include <QGuiApplication>
#include <QMenuBar>
#include <QMouseEvent>
#include <QParallelAnimationGroup>
#include <QScreen>
#include <QPixmap>
#include <QPointer>
#include <QPropertyAnimation>
#include <QTimer>
#include <functional>

namespace stencil::support {

  // Re-arms on Hide: a submenu is the SAME QMenu instance shown many times per session.
  // `origin` is a resolver because a submenu's origin is only known once Show fires.
  class MenuReveal : public QObject {
   public:
    MenuReveal(QMenu* menu, std::function<QPoint()> origin, int ms)
        : QObject(menu), menu(menu), origin(std::move(origin)), ms(ms) {
      menu->installEventFilter(this);
      // aboutToHide, NOT QEvent::Hide: the popup must still be on screen to photograph.
      QObject::connect(menu, &QMenu::aboutToHide, this, [this] {
        if (!this->menu || pourMenuOut(this->menu, this->origin())) return;
        dropPopupGhosts(*this->menu);   // a grow still in flight
        // Transition: back into it. Ungated: aboutToHide comes from hideEvent, the popup already hidden (grab still works).
        if (isTransitionMotionOk()) shrinkPopupOut(*this->menu, this->origin());
        else dustMenuOut(this->menu, this->origin(), this->ms);
      });
    }

   protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
      if (watched == menu && event->type() == QEvent::Show && !played) {
        played = true;
        // Veiled on the Show itself: play() runs a tick later and a keyboard-opened
        // submenu would get a full-size frame in between.
        menu->setWindowOpacity(0.0);
        // Deferred one tick: Show can fire inside QMenu::popup()/internalDelayedPopup(), and grabbing or
        // animating reentrantly there corrupts QMenu's sloppy-hover bookkeeping.
        QPointer<QMenu> guard(menu);
        QTimer::singleShot(0, menu, [this, guard] {
          if (guard && guard->isVisible()) play();
        });
      } else if (watched == menu && event->type() == QEvent::Hide) {
        settle();
        played = false;
        settled = false;
      }
      return QObject::eventFilter(watched, event);
    }

   private:
    void play() {
      QMenu* m = menu;
      target = m->geometry();
      if (!target.isValid()) { m->setWindowOpacity(1.0); return; }
      const QPoint origin = this->origin();
      // Decided as it opens: the motion mode may have changed since the menu was built.
      if (motionReduced()) { m->setWindowOpacity(1.0); settled = true; return; }
      if (pourMenuIn(m, origin) || dustMenuIn(m, origin, ms) || growPicture(m, origin)) { settled = true; return; }
      // A speck at the click point, held at the same fractional spot as in the final rect (popupSlide.hpp).
      const QRect start = slideStartRect(target, origin);
      // The chat menu is fixed-width and setGeometry clamps to constraints; settle() restores.
      savedMin = m->minimumSize();
      m->setMinimumSize(1, 1);
      m->setWindowOpacity(0.0);
      m->setGeometry(start);

      auto* geo = new QPropertyAnimation(m, "geometry", this);
      geo->setDuration(motionMs(MENU_MS * ms / MENU_POPUP_DUST_MS));  // the fallback keeps the ratio
      geo->setStartValue(start);
      geo->setEndValue(target);
      geo->setEasingCurve(QEasingCurve::OutCubic);
      auto* fade = new QPropertyAnimation(m, "windowOpacity", this);
      fade->setDuration(motionMs(MENU_MS * ms / MENU_POPUP_DUST_MS));
      fade->setKeyValueAt(0.0, 0.0);   // opaque while still small, so it is seen growing
      fade->setKeyValueAt(0.08, 1.0);
      fade->setKeyValueAt(1.0, 1.0);
      group = new QParallelAnimationGroup(this);
      group->addAnimation(geo);
      group->addAnimation(fade);
      connect(group, &QParallelAnimationGroup::finished, this, [this] { settle(); });
      group->start(QAbstractAnimation::DeleteWhenStopped);
    }

    // Transition: the menu's picture grows out of the click (browser overlays.css menuPop), the live rows unveiled as it lands.
    bool growPicture(QMenu* m, const QPoint& origin) {
      QLabel* ghost = isTransitionMotionOk() ? popupPictureGhost(*m, target) : nullptr;
      if (!ghost) return false;
      QEasingCurve pop(QEasingCurve::BezierSpline); pop.addCubicBezierSegment(QPointF(0.22, 0.61), QPointF(0.36, 1), QPointF(1, 1));
      playPopupGhost(ghost, slideStartRect(target, origin, 0.05), target, motionMs(MENU_GROW_MS), pop, {{0.0, 0.0}, {0.08, 1.0}, {1.0, 1.0}},
                     [guard = QPointer<QMenu>(m)] { if (guard && guard->isVisible()) guard->setWindowOpacity(1.0); });
      return true;
    }
    static constexpr int MENU_GROW_MS = 260;   // overlays.css #ctx-menu.ctx-open: menuPop 0.26s

    // Idempotent.
    void settle() {
      if (group) { group->stop(); group = nullptr; }  // stop → DeleteWhenStopped
      if (!menu || !played || settled) return;
      settled = true;
      menu->setMinimumSize(savedMin);
      menu->setWindowOpacity(1.0);
      if (target.isValid() && menu->isVisible()) menu->setGeometry(target);
    }

    QPointer<QMenu> menu;
    QPointer<QParallelAnimationGroup> group;
    std::function<QPoint()> origin;
    QRect target;
    QSize savedMin;
    int ms = MENU_POPUP_DUST_MS;
    bool played = false, settled = false;
  };

  // Backstop for Qt's own submenu-closing heuristic, off hovered() rather than native mouse moves (a
  // WA_TranslucentBackground popup loses those). Only POINTER hovers count, not a keyboard flyout's.
  class SubmenuCloseGuard : public QObject {
   public:
    SubmenuCloseGuard(QMenu* sub, QMenu* parent, QAction* parentAction)
        : QObject(sub), sub(sub), parent(parent), parentAction(parentAction) {
      parent->installEventFilter(this);
      sub->installEventFilter(this);
      timer.setSingleShot(true);
      connect(&timer, &QTimer::timeout, this, [this] {
        if (!this->sub || !this->sub->isVisible() || !this->parent) return;
        // Check geometry, not Enter/Leave: a diagonal move may already have reached `sub`.
        if (this->sub->geometry().contains(QCursor::pos())) return;
        if (this->sub->geometry().contains(this->parent->mapToGlobal(pointer))) return;
        // MenuReveal's aboutToHide handler already flies this close; dusting here flies it twice.
        this->sub->hide();
      });
      connect(parent, &QMenu::hovered, this, [this](QAction* a) {
        if (a == this->parentAction) { timer.stop(); lastHovered = a; return; }
        // hovered(QAction*) re-fires for the row already hovered; only a new row restarts the clock.
        if (a == lastHovered) return;
        lastHovered = a;
        if (!movedSinceShow || !pointerOnRow(a)) return;
        timer.start(graceMs());
      });
      // Never leave the timer armed against a `sub` (or parent) that is already gone.
      connect(parent, &QMenu::aboutToHide, this, [this] { timer.stop(); });
    }

   protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
      if (watched == parent && event->type() == QEvent::MouseMove) {
        // Before the parent's own handler emits hovered(), so the flag is current then.
        const QPoint p = static_cast<QMouseEvent*>(event)->position().toPoint();
        if (p != pointer) { pointer = p; movedSinceShow = true; }
      } else if (watched == sub && event->type() == QEvent::Show) {
        movedSinceShow = false;
        timer.stop();
        placeBeside();
      }
      return QObject::eventFilter(watched, event);
    }

   private:
    // Qt lays a flyout over its parent's frame; it goes SUBMENU_GAP past the edge on the side Qt
    // chose, or the other side when that would leave the screen.
    void placeBeside() {
      if (!sub || !parent) return;
      const QRect p = parent->geometry();
      const QRect screen = sub->screen() ? sub->screen()->availableGeometry() : QRect();
      int x = sub->x() >= p.center().x() ? p.right() + 1 + SUBMENU_GAP : p.left() - SUBMENU_GAP - sub->width();
      if (!screen.isNull() && x + sub->width() > screen.right()) x = p.left() - SUBMENU_GAP - sub->width();
      sub->move(x, sub->y());
    }
    bool pointerOnRow(QAction* a) const {
      if (!parent || !a) return false;
      const QRect row = parent->actionGeometry(a);
      return row.isValid() && row.contains(pointer);
    }

    // A submenu flipped LEFT sits across the parent's whole width, so it needs a longer grace.
    int graceMs() const {
      if (!sub || !parent || !parentAction) return 220;
      // actionGeometry() is parent-local; sub->geometry() is global.
      const QRect row = parent->actionGeometry(parentAction);
      if (!row.isValid()) return 220;
      const int rowGlobalLeft = parent->mapToGlobal(row.topLeft()).x();
      return sub->geometry().left() < rowGlobalLeft ? 480 : 220;
    }

    QPointer<QMenu> sub;
    QPointer<QMenu> parent;
    QPointer<QAction> parentAction;
    QPointer<QAction> lastHovered;
    QTimer timer;
    QPoint pointer{-1, -1};      // last mouse-move position seen on the parent (local)
    bool movedSinceShow = false;  // …and whether it moved at all since `sub` came up
  };

  // A button's menu is built ONCE and popped many times, so this plays on every Show.
  class MenuFlight : public QObject {
   public:
    MenuFlight(QMenu* menu, QWidget* anchor) : QObject(menu), menu(menu), anchor(anchor) {
      // Named so a test can see the wiring; the flight itself is skipped offscreen.
      setObjectName(QStringLiteral("stencilMenuFlight"));
      menu->installEventFilter(this);
      // aboutToHide, NOT QEvent::Hide: the popup must still be on screen to photograph.
      QObject::connect(menu, &QMenu::aboutToHide, this, [this] {
        if (this->menu && this->anchor) dismissPopup(*this->menu, this->anchor, MENU_POPUP_DUST_MS);
      });
    }

   protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
      if (watched == menu && event->type() == QEvent::Show && menu && anchor)
        revealPopup(*menu, anchor, MENU_POPUP_DUST_MS);
      return QObject::eventFilter(watched, event);
    }

   private:
    QPointer<QMenu> menu;
    QPointer<QWidget> anchor;
  };
}  // namespace stencil::support
