#include "controlReveal.hpp"
#include "modeGhost.hpp"
#include "../../genie/GenieGhost.hpp"
#include "../../motionPrefs.hpp"

namespace stencil::gui {

  namespace {
    // Under Neon the group lights up (or goes dark) as a Neon window does, from its left edge (browser revealControls
    // pours it through the genie, which Neon paints); false where it cannot fly, and the slide takes over.
    bool neonReveal(QWidget* host, const QPixmap& pm, const QRect& at, bool opening, int ms, std::function<void()> done = {}) {
      if (!support::isNeonMotion() || !host || pm.isNull()) return false;
      const QRect g(host->mapToGlobal(at.topLeft()), at.size());
      return support::genie::fly(host, pm, g, QRect(g.left(), g.center().y() - 1, 2, 2), opening, /*asWindow=*/false,
                                 std::move(done), ms);
    }

    // The group's picture leaves in its cloud, or under Sliding / Transition slides out or shrinks inside its
    // closing slot over the veiled group; the veil it returns (null for a cloud) comes off as the slot shuts.
    QPointer<QGraphicsOpacityEffect> flyOut(QWidget* w, QWidget* host, const QPixmap& pm, const QRect& at) {
      if (ctl::flyReveal(w, pm, at, /*gather=*/false, CONTROL_REVEAL_OUT_MS)) return nullptr;
      if (neonReveal(host, pm, at, /*opening=*/false, CONTROL_REVEAL_OUT_MS)) return veilBehindDust(w);
      if (!playModeGhost(host, pm, at, at, /*in=*/false, Qt::Horizontal, CONTROL_REVEAL_OUT_MS)) return nullptr;
      return veilBehindDust(w);
    }

    // …and arrives: out of its cloud, the veil lifting late, or under Sliding / Transition slid in or grown,
    // veiled until it lands; with neither the veil comes off at once (browser revealControls).
    void flyIn(QPointer<QWidget> guard, QWidget* host, const QPixmap& pm, const QRect& at,
               QPointer<QGraphicsOpacityEffect> veil) {
      const auto unveil = [guard, veil] {
        if (guard && veil && guard->graphicsEffect() == veil) guard->setGraphicsEffect(nullptr);
      };
      if (!ctl::flyReveal(guard, pm, at, /*gather=*/true, CONTROL_REVEAL_IN_MS)) {
        if (neonReveal(host, pm, at, /*opening=*/true, CONTROL_REVEAL_IN_MS, unveil)) return;
        if (!playModeGhost(host, pm, at, at, /*in=*/true, Qt::Horizontal, CONTROL_REVEAL_IN_MS, unveil)) unveil();
        return;
      }
      auto* fade = new QPropertyAnimation(veil, "opacity", veil);
      fade->setDuration(support::motionMs(CONTROL_REVEAL_IN_MS));
      fade->setKeyValueAt(0.0, 0.0);
      fade->setKeyValueAt(CONTROL_REVEAL_VEIL_STOP, 0.0);
      fade->setKeyValueAt(1.0, 1.0);
      QObject::connect(fade, &QPropertyAnimation::finished, guard, unveil);
      fade->start(QAbstractAnimation::DeleteWhenStopped);
    }
  }  // namespace

  // The slot slides with the dust, or the neighbour jumps sideways. Safe on null;
  // `dust=false` settles any flight and sets visibility outright.
  void revealControls(QWidget* w, bool show, bool dust) {
    if (!w) return;
    if (QObject* slide = w->property(REVEAL_SLIDE_PROPERTY).value<QObject*>())
      if (slide->property(REVEAL_OPENING_PROPERTY).toBool() != show) ctl::settleReveal(w);
    if (w->isVisibleTo(w->parentWidget()) == show) { w->setVisible(show); return; }
    ctl::settleReveal(w);
    if (!dust) { w->setVisible(show); return; }
    QWidget* host = w->window();
    // A row not on screen (a hidden bar's first fill) just takes its state: a shrink nobody saw slid the rest (user report).
    const QWidget* row = w->parentWidget();
    if (w->property(NO_CONTROL_REVEAL_PROPERTY).toBool() || support::motionReduced()
        || !host || !host->isVisible() || (row && !row->isVisible())) {
      w->setVisible(show);
      return;
    }
    if (!show) {
      const QPixmap pm = ctl::groupShot(w);
      const QRect at(w->mapTo(host, QPoint(0, 0)), w->size());
      const int naturalW = w->width();
      const int savedMax = ctl::parkMaxWidth(w);
      const QPointer<QGraphicsOpacityEffect> modeVeil = flyOut(w, host, pm, at);
      auto* shrink = new QPropertyAnimation(w, MAX_WIDTH_PROPERTY, w);
      shrink->setDuration(support::motionMs(CONTROL_REVEAL_OUT_MS));
      shrink->setStartValue(naturalW);
      shrink->setEndValue(0);
      // Not InCubic: a strong ease-in barely moves for 200ms then snaps shut.
      shrink->setEasingCurve(QEasingCurve::InOutCubic);
      QPointer<QWidget> guard(w);
      QObject::connect(shrink, &QPropertyAnimation::finished, w, [guard, savedMax, modeVeil] {
        if (!guard) return;
        if (modeVeil && guard->graphicsEffect() == modeVeil) guard->setGraphicsEffect(nullptr);
        guard->setVisible(false);
        ctl::handBackMaxWidth(guard, savedMax);
      });
      ctl::trackSlide(w, shrink, /*isOpening=*/false);
      shrink->start(QAbstractAnimation::DeleteWhenStopped);
      return;
    }
    // Veil and width both start at zero BEFORE Show, so nothing paints at full size first.
    const int savedMax = ctl::parkMaxWidth(w);
    w->setMaximumWidth(0);
    QGraphicsOpacityEffect* veil = veilBehindDust(w);
    w->setVisible(true);
    QPointer<QWidget> guard(w);
    QPointer<QGraphicsOpacityEffect> veilGuard(veil);
    QTimer::singleShot(0, w, [guard, veilGuard, savedMax] {
      if (!guard || !veilGuard || guard->graphicsEffect() != veilGuard) return;
      QWidget* host = guard->window();
      if (!guard->isVisible() || !host) {
        guard->setGraphicsEffect(nullptr);
        ctl::handBackMaxWidth(guard, savedMax);
        return;
      }
      // Detached for the grab: a QGraphicsEffect's cached source can outlive a same-turn
      // setOpacity() and grab a stale (black) frame.
      guard->setGraphicsEffect(nullptr);
      guard->setMaximumWidth(savedMax);
      // The live width (an expanding group is wider than its hint), floored at the hint:
      // layouts reflow asynchronously and mid-swap the live width can be a stale sliver.
      if (QWidget* p = guard->parentWidget())
        if (QLayout* pl = p->layout()) pl->activate();
      const QSize hint = guard->sizeHint().expandedTo(QSize(1, guard->height()));
      const QSize natural(std::max(hint.width(), guard->width()), hint.height());
      if (guard->size() != natural) guard->resize(natural);
      const QPixmap pm = ctl::groupShot(guard);
      const int naturalW = natural.width();
      const QRect at(guard->mapTo(host, QPoint(0, 0)), natural);
      guard->setMaximumWidth(0);
      QGraphicsOpacityEffect* freshVeil = veilBehindDust(guard);
      QPointer<QGraphicsOpacityEffect> freshVeilGuard(freshVeil);
      flyIn(guard, host, pm, at, freshVeilGuard);
      auto* grow = new QPropertyAnimation(guard, MAX_WIDTH_PROPERTY, guard);
      grow->setDuration(support::motionMs(CONTROL_REVEAL_IN_MS));
      grow->setStartValue(0);
      grow->setEndValue(naturalW);
      grow->setEasingCurve(QEasingCurve::OutCubic);
      ctl::trackSlide(guard, grow, /*isOpening=*/true);
      QObject::connect(grow, &QPropertyAnimation::finished, guard, [guard, savedMax] {
        if (guard) ctl::handBackMaxWidth(guard, savedMax);
      });
      grow->start(QAbstractAnimation::DeleteWhenStopped);
    });
  }


  // Opacity only — the widget keeps its layout slot (Qt has no `visibility: hidden`).
  // Forming waits behind the motes (browser markForm).
  void paintRevealInPlace(QWidget* w, QWidget* host, bool out, int outMs, int inMs) {
    ctl::settleReveal(w);
    QGraphicsOpacityEffect* fx = veilBehindDust(w);
    const QRect at(w->mapTo(host, QPoint(0, 0)), w->size());
    // Opaque specks (ctl::markSpecks): tiles cut from line-art are nearly all transparent.
    const int cols = std::max(2, qRound(at.width() / 3.0));
    const int rows = std::max(2, qRound(at.height() / 3.0));
    const QPixmap specks = ctl::markSpecks(w->size(), cols, rows, host->devicePixelRatioF(),
                                           w->palette().color(QPalette::Window),
                                           w->palette().color(QPalette::WindowText));
    DisintegrateOverlay* cloud = DisintegrateOverlay::overPixmaps(
        specks, QPixmap(), at, host,
        out ? DisintegrateOverlay::Sweep::FALL : DisintegrateOverlay::Sweep::GATHER,
        cols, rows, out ? outMs : inMs, /*spread=*/1.0, /*pad=*/34,
        QString::fromLatin1(CONTROL_REVEAL_OBJECT_NAME));
    if (cloud) ctl::trackRevealFx(w, cloud);
    if (out || !cloud) {
      fx->setOpacity(out ? 0.0 : 1.0);
      return;
    }
    fx->setOpacity(0.0);
    auto* veil = new QPropertyAnimation(fx, "opacity", fx);
    veil->setDuration(support::motionMs(inMs));
    veil->setKeyValueAt(0.0, 0.0);
    veil->setKeyValueAt(CONTROL_REVEAL_VEIL_STOP, 0.0);
    veil->setKeyValueAt(1.0, 1.0);
    QPointer<QGraphicsOpacityEffect> fxGuard(fx);
    QObject::connect(veil, &QPropertyAnimation::finished, fx,
                     [fxGuard] { if (fxGuard) fxGuard->setOpacity(1.0); });
    veil->start(QAbstractAnimation::DeleteWhenStopped);
  }
}  // namespace stencil::gui
