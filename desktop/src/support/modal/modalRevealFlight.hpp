#pragma once
// The window flight itself: the open/close ease a dialog rides, the filter that holds a closing
// dialog alive until its dust has landed, and the dialog-level entry both directions go through.
#include "modalRevealParts.hpp"
#include "../genie/GenieGhost.hpp"
#include "../display/macWindows.hpp"

#include <algorithm>
#include <climits>
#include <optional>

namespace stencil::support {

  // A DialogLanding's point until the next dialog to show claims it (DialogCentreFilter).
  std::optional<QPoint>& pendingLanding() {
    static std::optional<QPoint> at;
    return at;
  }

  DialogLanding::DialogLanding(const QPoint& at) { pendingLanding() = at; }
  DialogLanding::~DialogLanding() { pendingLanding().reset(); }

  bool moveToLanding(QWidget& win) {
    if (!pendingLanding()) return false;
    const QPoint at = *pendingLanding();
    pendingLanding().reset();
    const QScreen* screen = QGuiApplication::screenAt(at);
    veilForReveal(win);
    win.move(topLeftAt(at, win.frameGeometry().size(), (screen ? screen : QGuiApplication::primaryScreen())->availableGeometry()));
    win.raise();
    win.activateWindow();
    revealWindow(win, nullptr, cursorOrigin(at));
    return true;
  }

  bool claimLanding(QDialog& dlg) {
    if (!pendingLanding()) return false;
    dlg.setProperty(LANDING_PROPERTY, *pendingLanding());
    pendingLanding().reset();
    return true;
  }

  // Sliding pours the window into its icon (support/genie); false leaves the plain ghost to fly.
  bool flyGenie(QWidget* host, const QPixmap& shot, const QRect& win, const QRect& icon, bool opening,
                const QWidget* surface, std::function<void()> done) {
    if (!isSlideMotionOk() || !host) return false;
    const QRect hostBox(host->mapToGlobal(QPoint(0, 0)), host->size());
    const QRect span = win.united(icon);
    const bool own = gui::DisintegrateOverlay::floatOver(host, span, surface) || !hostBox.contains(span);
    return genie::fly(host, shot, win, icon, opening, own, std::move(done), genie::windowFlightMs(opening));
  }

  // An icon's centre x (GLOBAL) while it is on its window; INT_MIN once a folded row has moved it off.
  int anchorX(const QWidget* anchor, const QWidget* host) {
    if (!anchor || !host) return INT_MIN;
    const int x = anchor->mapToGlobal(QPoint(anchor->width() / 2, 0)).x();
    const QRect box(host->mapToGlobal(QPoint(0, 0)), host->size());
    return x >= box.left() && x <= box.right() ? x : INT_MIN;
  }
  // The strip of the window's top edge at `x` (mid-window for INT_MIN), never off it: where a close goes
  // once the icon's row folds away.
  QRect edgeAbove(int x, const QWidget* host) {
    const QRect box(host->mapToGlobal(QPoint(0, 0)), host->size());
    const int lo = box.left() + 12, hi = std::max(lo, box.right() - 12);
    return QRect(std::clamp(x == INT_MIN ? box.center().x() : x, lo, hi) - 4, box.top(), 8, 2);
  }

  void flyWindow(QWidget& w, QWidget* anchor, bool opening, std::function<void()> after,
                 const QRect& from = QRect()) {
    QPointer<QWidget> guard(&w);
    // A declined flight must not leave a window veiled by veilForReveal.
    const auto land = [guard, opening, &after] {
      if (guard && opening) guard->setWindowOpacity(1.0);
      if (after) after();
    };
    // No icon to hand (its row hidden: folded, or fullscreen's), the window it belongs to hosts the flight.
    QWidget* host = anchor ? anchor->window() : w.parentWidget() ? w.parentWidget()->window() : nullptr;
    const QRect target(w.mapToGlobal(QPoint(0, 0)), w.size());
    settleLayout(w);
    const QPixmap shot = ModalBackdrop::cleanShot(&w);
    if (!host || !target.isValid() || shot.isNull()) return land();
    // Its icon's row away, it opens from and closes to the window's top edge above it (browser imageAnchor edgeAbove).
    const bool away = !anchor || gui::toolbarAway(anchor);
    QRect icon = from.isValid() ? from
                 : away ? edgeAbove(anchor ? anchorX(anchor, host) : target.center().x(), host)
                        : originRect(anchor, target, QRect(), host);
    if (icon == target) return land();
    const QRect start = opening ? icon : target;
    const QRect to = opening ? target : icon;
    if (opening) w.setWindowOpacity(0.0);
    if (flySurfaceDust(host, shot, target, icon, opening, inkOf(w), &w)) {
      if (opening && guard) fadeUpBehindDust(guard);
      if (after) after();
      return;
    }
    const auto landed = [guard, opening, after] {
      if (guard && opening) guard->setWindowOpacity(1.0);
      if (after) after();
    };
    if (flyGenie(host, shot, target, icon, opening, &w, landed)) return;
    QLabel* ghost = makeGhost(host, shot, start, to, &w);
    flyGhost(ghost, host, start, to, opening ? OPEN_MS : CLOSE_MS,
             opening ? 0.0 : 1.0, opening ? 1.0 : 0.0, opening ? openEase() : closeEase(), landed);
  }

  // Parented to the dialog; fires once — a dialog can be hidden again on its way to
  // destruction, and a second flight would fly an already-landed ghost.
  class CloseFlight : public QObject {
   public:
    CloseFlight(QDialog* dlg, QPointer<QWidget> anchor, QRect anchorRect,
                std::shared_ptr<QPixmap> shot, QRect closeRect = QRect(),
                std::function<QRect(bool)> closeRectFor = {})
        : QObject(dlg), dlg(dlg), anchor(std::move(anchor)),
          anchorRect(anchorRect), closeRect(closeRect), closeRectFor(std::move(closeRectFor)),
          shot(std::move(shot)), fromAbove(!this->anchor && !anchorRect.isValid()),
          openX(anchorX(this->anchor.data(), this->anchor ? this->anchor->window() : nullptr)) {}

   protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
      // Spontaneous = the window server hid it (a desktop or app switch), not a close.
      if (event->type() == QEvent::Hide && !event->spontaneous() && watched == dlg && !flown
          && !dlg->property(REMODAL_PROPERTY).toBool()) {
        flown = true;
        fly();
      }
      return QObject::eventFilter(watched, event);
    }

   private:
    void fly() {
      if (!dlg) return;
      // Asked HERE, not at install: the settings dialog live-applies its own Motion rows.
      if (motionReduced()) return;
      const QRect target = dlg->geometry();
      QWidget* host = hostFor(*dlg);
      // Re-photograph NOW (grab() renders a hidden widget): the open-time shot is stale
      // once the content changed; it is only the fallback for a render that yields nothing.
      QPixmap shot = ModalBackdrop::cleanShot(dlg);
      if (shot.isNull() && this->shot) shot = *this->shot;
      if (!host || !target.isValid() || shot.isNull()) return;
      // done() sets the result before the hide this runs on, so the outcome is already known.
      QRect outcome = closeRectFor ? closeRectFor(dlg->result() == QDialog::Accepted) : QRect();
      if (!outcome.isValid()) outcome = closeRect;
      QRect to = outcome.isValid() ? outcome
                                   : originRect(anchor.data(), target, anchorRect, host);
      if (!outcome.isValid() && anchor && gui::toolbarAway(anchor.data()))
        to = edgeAbove(openX != INT_MIN ? openX : anchorX(anchor.data(), host), host);
      // An opener gone by close time pours into the canvas; one that fell from above rises back.
      if (!outcome.isValid() && !fromAbove && !anchorOnScreen(anchor.data(), anchorRect)
          && !gui::toolbarAway(anchor.data())) {
        const QRect home = canvasHomeRect(host);
        if (home.isValid()) to = home;
      }
      if (to == target) return;
      holdOnScreen(dlg, 50);   // three frames: the flight maps a frame or two late, the dialog stands in till then
      if (flySurfaceDust(host, shot, target, to, false, inkOf(*dlg), dlg)) return;
      if (flyGenie(host, shot, target, to, false, dlg, nullptr)) return;
      QLabel* ghost = makeGhost(host, shot, target, to, dlg);
      ghost->repaint();
      flyGhost(ghost, host, target, to, CLOSE_MS, 1.0, 0.0, closeEase(), nullptr);
    }

    QPointer<QDialog> dlg;
    QPointer<QWidget> anchor;
    QRect anchorRect;
    QRect closeRect;
    std::function<QRect(bool)> closeRectFor;
    std::shared_ptr<QPixmap> shot;
    bool fromAbove = false;   // no icon and no rect at open: the flight fell from the window's top
    int openX = INT_MIN;      // the icon's x as the dialog opened, while its row was still on the window
    bool flown = false;
  };

  // With no flight to hide behind, the layout (scrollbar included) settles before the first paint.
  class SettleOnShow : public QObject {
   public:
    explicit SettleOnShow(QWidget* w) : QObject(w) {
      setObjectName(QStringLiteral("stencilSettleOnShow"));
      w->installEventFilter(this);
    }

   protected:
    bool eventFilter(QObject* o, QEvent* e) override {
      if (e->type() == QEvent::Show) settleLayout(*static_cast<QWidget*>(o));
      return QObject::eventFilter(o, e);
    }
  };

  // Split from the public entry point so the watcher can play it WITHOUT claiming the dialog.
  void flyDialog(QDialog& dlg, QWidget* anchor, const QRect& anchorRect,
                 const QRect& closeRect = QRect(),
                 std::function<QRect(bool)> closeRectFor = {}) {
    QPointer<QDialog> guard(&dlg);
    QPointer<QWidget> anchorGuard(anchor);
    auto shotWhileOpen = std::make_shared<QPixmap>();

    if (motionReduced()) {
      if (!dlg.findChild<QObject*>(QStringLiteral("stencilSettleOnShow"), Qt::FindDirectChildrenOnly))
        new SettleOnShow(&dlg);
    } else {
      // Transparent BEFORE exec() maps it, else the real window flashes at full size first.
      dlg.setWindowOpacity(0.0);
      const auto restore = [guard] { if (guard) guard->setWindowOpacity(1.0); };

      // 0-timer: geometry() is not the final box until exec() has laid the dialog out.
      QTimer::singleShot(0, &dlg, [guard, anchorGuard, anchorRect, restore, shotWhileOpen] {
        if (!guard || !guard->isVisible()) { restore(); return; }
        const QRect target(guard->mapToGlobal(QPoint(0, 0)), guard->size());
        QWidget* host = hostFor(*guard);
        settleLayout(*guard);   // the scrollbar in, before the photograph
        const QPixmap shot = ModalBackdrop::cleanShot(guard);
        *shotWhileOpen = shot;
        if (!host || !target.isValid() || shot.isNull()) { restore(); return; }
        const QVariant landing = guard->property(LANDING_PROPERTY);
        const QRect from = landing.isValid() ? cursorOrigin(landing.toPoint())
                                             : originRect(anchorGuard.data(), target, anchorRect, host);
        if (from == target) { restore(); return; }
        if (flySurfaceDust(host, shot, target, from, true, inkOf(*guard), guard)) { fadeUpBehindDust(guard); return; }
        if (flyGenie(host, shot, target, from, true, guard, restore)) return;
        QLabel* ghost = makeGhost(host, shot, from, target, guard);
        flyGhost(ghost, host, from, target, OPEN_MS, 0.0, 1.0, openEase(), restore);
      });
    }

    // Driven off the dialog's own Hide, NOT QDialog::finished: done() hides first and
    // emits a beat later, and in that gap the window server has already unmapped it.
    dlg.installEventFilter(new CloseFlight(&dlg, anchorGuard, anchorRect, shotWhileOpen, closeRect,
                                           std::move(closeRectFor)));
  }
}  // namespace stencil::support
