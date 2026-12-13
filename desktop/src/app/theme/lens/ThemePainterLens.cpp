// The theme switch dragged out as a lens (browser twin js/ui/drag/themeLens.js): the other theme is
// photographed at idle once the pointer reaches the switch (or as a drag starts, if it is not) and
// only previewed; a release anywhere, or Escape, takes the lens down and switches nothing.
#include "MainWindow.hpp"
#include "ThemePainter.hpp"
#include "ThemeLens.hpp"
#include "CanvasWidget.hpp"
#include "iconDrag.hpp"
#include "../../../support/skin/SkinLookStrategy.hpp"
#include "../../../support/skinPrefs.hpp"

#include "AppTooltip.hpp"

#include <QScrollArea>
#include <QTimer>
#include <QToolButton>

#include <functional>
#include <utility>

namespace stencil::gui {

  namespace {
    // A rest on the switch photographs the other theme so a drag opens its lens at once. Never a pass, whose restyle
    // and grab stalled a toolbar sweep, nor a press, whose two restyles held the click's own switch back (user
    // reports): a drag before the rest photographs on demand.
    constexpr int PRIME_REST_MS = 300;
    class LensPrimer : public QObject {
     public:
      LensPrimer(QObject* button, std::function<void()> prime, std::function<void()> forget)
          : QObject(button), prime(std::move(prime)), forget(std::move(forget)) {
        idle.setSingleShot(true);
        QObject::connect(&idle, &QTimer::timeout, this, [this] { this->prime(); });
      }

     protected:
      bool eventFilter(QObject*, QEvent* e) override {
        if (e->type() == QEvent::Enter) idle.start(PRIME_REST_MS);
        if (e->type() == QEvent::MouseButtonPress) idle.stop();
        if (e->type() == QEvent::Leave) { idle.stop(); forget(); }
        return false;
      }

     private:
      std::function<void()> prime, forget;
      QTimer idle;
    };
  }  // namespace

  void ThemePainter::installThemeLens() {
    for (QToolButton* b : w.findChildren<QToolButton*>()) {
      if (b->defaultAction() != hooks.acts->theme) continue;
      support::IconDragHooks drag;
      drag.ghostCentred = true;   // the switch sits in the lens's middle
      drag.start = [this](const QPoint&, const QPoint& global) {
        openLens(global);
        return true;
      };
      drag.move = [this](const support::IconDragPoint& p) {
        if (lens) static_cast<ThemeLens*>(lens.data())->follow(p.global);
      };
      // A preview only: let go anywhere, or Escape, closes the lens and switches nothing.
      drag.drop = [this](const support::IconDragPoint&) { closeLens(); };
      drag.cancel = [this] { closeLens(); };
      support::installIconDrag(b, std::move(drag));
      const auto prime = [this, b] { if (!support::iconDragActive(b)) primeLens(); };
      b->installEventFilter(new LensPrimer(b, prime, [this] { primed = QPixmap(); }));
    }
  }

  // As in the browser, a session skin opens no lens; nor does a wipe in flight or an open popover,
  // which the photograph would carry. The drag goes on without one.
  bool ThemePainter::isLensAllowed() const {
    return support::skinTraits().isLensAllowed && !hooks.painted->swapping() && !hooks.popover->isOpen() && !hooks.tearingDown() && w.isVisible();
  }

  QString ThemePainter::lensKey() const {
    return QStringLiteral("%1|%2|%3x%4").arg(hooks.painted->dark).arg(hooks.painted->accent).arg(w.width()).arg(w.height());
  }

  void ThemePainter::primeLens() {
    if (lens || !isLensAllowed() || (!primed.isNull() && primedKey == lensKey())) return;
    primed = otherThemeShot();
    primedKey = lensKey();
  }

  void ThemePainter::openLens(const QPoint& global) {
    closeLens();
    if (!isLensAllowed()) return;
    QPixmap shot = primedKey == lensKey() ? std::exchange(primed, QPixmap()) : QPixmap();
    if (shot.isNull()) shot = otherThemeShot();
    QRect picture;
    if (hooks.canvas()->hasImage()) {
      const QWidget* port = hooks.scroll()->viewport();
      picture = QRect(hooks.canvas()->mapTo(&w, QPoint(0, 0)), hooks.canvas()->size()) &
                QRect(port->mapTo(&w, QPoint(0, 0)), port->size());
    }
    auto* view = new ThemeLens(&w, std::move(shot), picture);
    view->follow(global);
    lens = view;
  }

  void ThemePainter::closeLens(std::function<void()> done) {
    if (lens) static_cast<ThemeLens*>(lens.data())->dismiss(std::move(done));
    else if (done) done();
    lens = nullptr;
  }

  // The window as the other theme paints it: restyled, photographed and put back with no event-loop
  // turn between, so neither restyle reaches the screen; the override is the session's alone.
  QPixmap ThemePainter::otherThemeShot() {
    const std::optional<bool> forced = support::forcedDark();
    hooks.painted->silent = true;
    support::setForcedDark(!hooks.painted->dark);
    hooks.applyTheme(false);
    QWidget* dust = appTooltip() ? appTooltip()->liveDust() : nullptr;   // a tip's, never the window's
    const bool dusty = dust && dust->isVisible();
    if (dusty) dust->hide();
    const QPixmap shot = w.grab();
    if (dusty) dust->show();
    if (forced) support::setForcedDark(*forced);
    else support::clearForcedDark();
    hooks.applyTheme(false);
    hooks.painted->silent = false;
    return shot;
  }

}  // namespace stencil::gui
