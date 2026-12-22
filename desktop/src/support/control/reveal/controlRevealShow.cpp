#include "controlReveal.hpp"
#include "modeGhost.hpp"
#include "revealNeon.hpp"
#include "revealRow.hpp"
#include "../../motionPrefs.hpp"
#include "onScreen.hpp"
#include "../WrapRow.hpp"
#include "../../easeWindowHeight.hpp"   // reaskUp

#include <QTimer>
#include <QVariantAnimation>
#include <vector>

namespace stencil::gui {

  namespace {
    // Under Neon the group's rim is traced in light, or with an opener the light is led out of it through each field,
    // while its picture wipes in or is cut away (browser revealControls neonFx → revealNeon.js neonReveal).
    bool neonReveal(QWidget* w, const QPixmap& pm, const QRect& at, bool opening, int ms, QWidget* from,
                    const QVector<QRect>& fields, std::function<void()> done = {}) {
      if (!support::isNeonMotion() || support::motionReduced()) return false;
      return playNeonReveal(w, opening, ms, pm, at, fields, from, std::move(done));
    }

    // The group's picture leaves in its cloud, or under Sliding / Transition slides out or shrinks inside its
    // closing slot over the veiled group; the veil it returns (null for a cloud) comes off as the slot shuts.
    QPointer<QGraphicsOpacityEffect> flyOut(QWidget* w, QWidget* host, const QPixmap& pm, const QRect& at, QWidget* from) {
      if (ctl::flyReveal(w, pm, at, /*gather=*/false, CONTROL_REVEAL_OUT_MS)) return nullptr;
      if (neonReveal(w, pm, at, /*opening=*/false, CONTROL_REVEAL_OUT_MS, from, neonFieldsOf(w))) return veilBehindDust(w);
      if (!playModeGhost(host, pm, at, at, /*in=*/false, Qt::Horizontal, CONTROL_REVEAL_OUT_MS)) return nullptr;
      return veilBehindDust(w);
    }

    // …and arrives: out of its cloud, the veil lifting late, or under Sliding / Transition slid in or grown,
    // veiled until it lands; with neither the veil comes off at once (browser revealControls).
    void flyIn(QPointer<QWidget> guard, QWidget* host, const QPixmap& pm, const QRect& at,
               QPointer<QGraphicsOpacityEffect> veil, QWidget* from, const QVector<QRect>& fields) {
      const auto unveil = [guard, veil] {
        if (guard && veil && guard->graphicsEffect() == veil) guard->setGraphicsEffect(nullptr);
      };
      if (!ctl::flyReveal(guard, pm, at, /*gather=*/true, CONTROL_REVEAL_IN_MS)) {
        if (neonReveal(guard, pm, at, /*opening=*/true, CONTROL_REVEAL_IN_MS, from, fields, unveil)) return;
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

    // A group Neon leads out of its opener rides the light's own eases (browser ledByNeon).
    bool ledByNeon(QWidget* from) { return from && support::isNeonMotion(); }

    // The group's picture leaves while its slot shrinks shut; hidden, its width handed back, at the end.
    void slideClosed(QWidget* w, QWidget* host, QWidget* from) {
      const QPixmap pm = ctl::groupShot(w);
      const QRect at(w->mapTo(host, QPoint(0, 0)), w->size());
      const int naturalW = w->width();
      const int savedMax = ctl::parkMaxWidth(w);
      const QPointer<QGraphicsOpacityEffect> modeVeil = flyOut(w, host, pm, at, from);
      auto* shrink = new QPropertyAnimation(w, MAX_WIDTH_PROPERTY, w);
      shrink->setDuration(support::motionMs(CONTROL_REVEAL_OUT_MS));
      shrink->setStartValue(naturalW);
      shrink->setEndValue(0);
      // Not InCubic: a strong ease-in barely moves for 200ms then snaps shut.
      shrink->setEasingCurve(ledByNeon(from) ? neonFoldEase() : QEasingCurve(QEasingCurve::InOutCubic));
      QPointer<QWidget> guard(w);
      QObject::connect(shrink, &QPropertyAnimation::finished, w, [guard, savedMax, modeVeil] {
        if (!guard) return;
        if (modeVeil && guard->graphicsEffect() == modeVeil) guard->setGraphicsEffect(nullptr);
        guard->setVisible(false);
        ctl::handBackMaxWidth(guard, savedMax);
      });
      ctl::trackSlide(w, shrink, /*isOpening=*/false);
      ctl::followRow(shrink, w);
      shrink->start(QAbstractAnimation::DeleteWhenStopped);
    }

    // The opening flight, a turn after Show: measured at its landing width, then grown into it under its picture.
    void growOpen(QPointer<QWidget> guard, int savedMax, QWidget* from) {
      QWidget* host = guard->window();
      if (!guard->isVisible() || !host) {
        guard->setGraphicsEffect(nullptr);
        ctl::handBackMaxWidth(guard, savedMax);
        return;
      }
      // Detached for the grab: a QGraphicsEffect's cached source can outlive a same-turn
      // setOpacity() and grab a stale (black) frame.
      guard->setGraphicsEffect(nullptr);
      QPoint landing;
      const QSize natural = ctl::measureOpening(guard, savedMax, &landing);
      const QPixmap pm = ctl::groupShot(guard);
      const QVector<QRect> fields = neonFieldsOf(guard);
      const int naturalW = natural.width();
      const QRect at(landing, natural);
      guard->setMaximumWidth(0);
      QGraphicsOpacityEffect* freshVeil = veilBehindDust(guard);
      QPointer<QGraphicsOpacityEffect> freshVeilGuard(freshVeil);
      flyIn(guard, host, pm, at, freshVeilGuard, from, fields);
      auto* grow = new QPropertyAnimation(guard, MAX_WIDTH_PROPERTY, guard);
      grow->setDuration(support::motionMs(CONTROL_REVEAL_IN_MS));
      grow->setStartValue(0);
      grow->setEndValue(naturalW);
      grow->setEasingCurve(ledByNeon(from) ? neonGrowEase() : QEasingCurve(QEasingCurve::OutCubic));
      ctl::trackSlide(guard, grow, /*isOpening=*/true);
      ctl::followRow(grow, guard);
      QObject::connect(grow, &QPropertyAnimation::finished, guard, [guard, savedMax] {
        if (guard) ctl::handBackMaxWidth(guard, savedMax);
      });
      grow->start(QAbstractAnimation::DeleteWhenStopped);
    }

  }  // namespace

  // The row held at the height it ends at once every opening group stands at its parked width, a closing one gone (user
  // report: it grew a line mid-slide and the canvas jumped a row). Browser twin: viewportMetrics.js settledContentHeight.
  void holdRevealedRow(WrapRow* row) {
    if (!row || row->width() <= 0) return;
    std::vector<std::pair<QWidget*, int>> opening;
    for (QWidget* g : row->findChildren<QWidget*>()) {
      const QVariant parked = g->property(REVEAL_MAX_WIDTH_PROPERTY);
      const QObject* slide = g->property(REVEAL_SLIDE_PROPERTY).value<QObject*>();
      if (!parked.isValid() || !g->isVisibleTo(row) || (slide && !slide->property(REVEAL_OPENING_PROPERTY).toBool())) continue;
      opening.emplace_back(g, g->maximumWidth());
      g->setMaximumWidth(parked.toInt());
    }
    if (opening.empty()) return;
    const auto reask = [&] {
      for (const auto& [g, was] : opening) support::reaskUp(g, row);
      row->getFlow()->invalidate();
    };
    reask();
    const int ends = row->getFlow()->heightForWidth(row->width());
    for (const auto& [g, was] : opening) g->setMaximumWidth(was);
    reask();
    row->hold(ends);
    QPointer<WrapRow> guard(row);
    QTimer::singleShot(support::motionMs(CONTROL_REVEAL_IN_MS) + 150, row, [guard] { if (guard) guard->unhold(); });
  }

  // An instant show or hide. Qt's setVisible lays the parents out bottom-up at once, the opener's row first at its old
  // width, squeezing the opener (user report: the fields over the f(x,y) pill): so it shows at width 0, then its width
  // comes back with the row laid out top-down (revealRow.cpp).
  static void setVisibleInRow(QWidget* w, bool show) {
    // Off screen nothing is squeezed in sight, and a row measured before its window lays out pins a stacked height.
    if (!w->window() || !w->window()->isVisible()) { w->setVisible(show); return; }
    if (!show) { w->setVisible(false); ctl::layOutRow(w); return; }
    const int savedMax = ctl::parkMaxWidth(w);
    w->setMaximumWidth(0);
    w->setVisible(true);
    ctl::handBackMaxWidth(w, savedMax);
    if (ctl::layOutRow(w)) return;
    for (QWidget* p = w->parentWidget(); p && p->layout(); p = p->parentWidget()) {   // no row: Qt's own bottom-up pass
      p->layout()->activate();
      if (p->isWindow()) break;
    }
  }

  // The slot slides with the dust, or the neighbour jumps sideways. Safe on null;
  // `dust=false` settles any flight and sets visibility outright.
  void revealControls(QWidget* w, bool show, bool dust, QWidget* from) {
    if (!w) return;
    if (QObject* slide = w->property(REVEAL_SLIDE_PROPERTY).value<QObject*>())
      if (slide->property(REVEAL_OPENING_PROPERTY).toBool() != show) ctl::settleReveal(w);
    if (w->isVisibleTo(w->parentWidget()) == show) { w->setVisible(show); return; }
    ctl::settleReveal(w);
    if (!dust) { setVisibleInRow(w, show); return; }
    QWidget* host = w->window();
    // A row not on screen (a hidden bar's first fill) just takes its state: a shrink nobody saw slid the rest (user report).
    const QWidget* row = w->parentWidget();
    if (w->property(NO_CONTROL_REVEAL_PROPERTY).toBool() || support::motionReduced()
        || !host || !host->isVisible() || (row && !support::isOnScreen(row, row->rect() | QRect(0, 0, 1, 1)))) {
      setVisibleInRow(w, show);
      return;
    }
    if (!show) return slideClosed(w, host, from);
    // Veil and width both start at zero BEFORE Show, so nothing paints at full size first.
    const int savedMax = ctl::parkMaxWidth(w);
    w->setMaximumWidth(0);
    QGraphicsOpacityEffect* veil = veilBehindDust(w);
    w->setVisible(true);
    ctl::layOutRow(w);
    QPointer<QWidget> guard(w);
    QPointer<QGraphicsOpacityEffect> veilGuard(veil);
    QTimer::singleShot(0, w, [guard, veilGuard, savedMax, from = QPointer<QWidget>(from)] {
      if (!guard || !veilGuard || guard->graphicsEffect() != veilGuard) return;
      growOpen(guard, savedMax, from);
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
