// The row recipe Open Image's crop rows and the pairing windows' rows share, over chipDust.hpp.
#include "rowDust.hpp"
#include "chipDust.hpp"
#include "../motionPrefs.hpp"
#include "../theme/filterFade.hpp"
#include "../control/reveal/controlReveal.hpp"   // ctl::groupShot: what a row draws, on clear ground
#include "../control/reveal/edgeFlight.hpp"

#include <algorithm>

#include <QGraphicsOpacityEffect>
#include <QLayout>
#include <QPixmap>
#include <QPointer>
#include <QTimer>
#include <QVariantAnimation>
#include <QWidget>

namespace stencil::gui {

  namespace {
    constexpr const char* SLIDE_NAME = "stencilRowDustSlide";
    constexpr const char* HEADED = "stencilRowDustShown";   // where the row is headed, not where it stands
    constexpr const char* OPEN_PX = "stencilRowDustOpen";   // its content's height while it slides

    QVariantAnimation* ownSlide(QWidget* row) {
      return row->findChild<QVariantAnimation*>(QLatin1String(SLIDE_NAME), Qt::FindDirectChildrenOnly);
    }

    // The slide starts a turn after the window's ease, so its last frame came after the ease let go and
    // pinned the window to that frame's layout (a pixel's bump). It keeps the ease's time, a frame ahead.
    void keepPace(QVariantAnimation* slide, const std::function<QVariantAnimation*()>& mover) {
      static constexpr int LEAD_MS = 17;   // one 60 Hz frame
      QObject::connect(slide, &QAbstractAnimation::stateChanged, slide, [slide, mover](QAbstractAnimation::State now) {
        const QVariantAnimation* ease = now == QAbstractAnimation::Running && !slide->property(SLIDE_HELD_PROPERTY).toBool()
            ? mover() : nullptr;
        if (ease && ease->state() == QAbstractAnimation::Running)
          slide->setCurrentTime(std::min(slide->duration(), ease->currentTime() + LEAD_MS));
      });
    }

    // While the row slides, its content keeps its open layout and the row's edge cuts it (browser
    // row.js overflow: hidden): squeezed with the row, a card's field and buttons rode over each other.
    void clipContent(QVariantAnimation* slide, QWidget* row) {
      QObject::connect(slide, &QAbstractAnimation::stateChanged, row, [row](QAbstractAnimation::State now) {
        QLayout* l = row->layout();
        if (!l) return;
        l->setEnabled(now != QAbstractAnimation::Running);
        if (now == QAbstractAnimation::Running) l->setGeometry(QRect(0, 0, row->width(), row->property(OPEN_PX).toInt()));
        else l->activate();
      });
    }

    // Its own clock, named so the next call finds it; `step` rides every frame of it, `done` its end.
    void slideOwn(QWidget* row, bool show, const RowDust& how) {
      QVariantAnimation* slide = ownSlide(row);
      const bool fresh = !slide;
      dustRow(row, row, slide, show, how);
      if (!fresh || !slide) return;
      slide->setObjectName(QLatin1String(SLIDE_NAME));
      if (how.step) QObject::connect(slide, &QVariantAnimation::valueChanged, row, how.step);
      if (how.done) QObject::connect(slide, &QVariantAnimation::finished, row, how.done);
      if (how.mover) keepPace(slide, how.mover);
      clipContent(slide, row);
    }

    constexpr const char* ARRIVAL = "stencilRowDustArrival";   // the arrival a queued gather belongs to
    constexpr const char* LEAVE_VEIL = "stencilRowLeaveVeil";

    // Hidden once its slot has shut, a poured row gives its own paint back for whenever it shows next.
    void liftLeaveVeil(QWidget* row) {
      if (QGraphicsEffect* e = row->graphicsEffect(); e && e->objectName() == QLatin1String(LEAVE_VEIL))
        row->setGraphicsEffect(nullptr);
    }

    // `chip`: the keyword chip's fine cloud. Otherwise Open Image's preview's, both ways on its clock: a Projects
    // row's top-down crumble sat in place for 1.4s and read as stuck beside the browser's scatter (user report).
    DisintegrateOverlay* rowCloud(QWidget* host, QWidget* row, const QPixmap& shot, bool arriving, bool chip, double pace) {
      if (chip) return chipCloud(host, row, shot, arriving ? DisintegrateOverlay::Sweep::GATHER : DisintegrateOverlay::Sweep::FALL);
      return rowDustCloud(host, shot, QRect(row->mapTo(host, QPoint()), row->size()), arriving, pace);
    }

    // A row's open height at the width its layout hands it: a wrapped label's hint is taken elsewhere.
    int openHeight(QWidget* row) {
      if (!row->isVisible()) {
        row->setMinimumHeight(0);
        row->setMaximumHeight(0);
        row->setVisible(true);
        if (QLayout* l = row->parentWidget()->layout()) l->activate();
      }
      return row->hasHeightForWidth() ? row->heightForWidth(row->width()) : row->sizeHint().height();
    }
  }  // namespace

  void dustRow(QObject* owner, QWidget* row, QVariantAnimation*& slide, bool arriving, const RowDust& how) {
    QWidget* host = row->parentWidget();
    if (!host || support::motionReduced() || how.quiet) {
      liftLeaveVeil(row);
      row->setProperty(ROW_HOLD_MS_PROPERTY, 0);   // no slot is held: an earlier animated leave's hold is not this one's
      if (slide) slide->stop();
      row->setMinimumHeight(0);
      row->setMaximumHeight(QWIDGETSIZE_MAX);
      row->setVisible(arriving);
      return;
    }
    const auto picture = [&how](QWidget* r) { return how.ownShot ? r->grab() : ctl::groupShot(r); };
    if (!arriving) {
      const QPixmap shot = picture(row);
      // Sliding / Transition: a chip slides out whole; an item pours into its list's left edge, a Projects row's way.
      bool stands = false, poured = false;   // a cloud or a pour stands in for the row: it hides, as a Projects row blanks
      if (!shot.isNull() && !(stands = rowCloud(host, row, shot, false, how.chip, how.pace) != nullptr)) {
        if (how.chip) modeFlight(host, row, shot, false, how.flightMs);
        else stands = poured = edgeAway(host, edgeShot(row), QRect(row->mapTo(host, QPoint()), row->size()), how.pace);
      }
      if (stands && !how.chip) veilBehindDust(row)->setObjectName(QLatin1String(LEAVE_VEIL));
      // A pour is the arrival played backwards: the slot stays open until the picture is home, then shuts.
      // A cloud keeps the slot open for its first half: shut at once, the window shrank and clipped it away.
      const int holdMs = stands && !how.chip && how.holdSlot ? support::motionMs(poured ? edgeFlightMs(how.pace) : qRound(CANVAS_DUST_MS / how.pace / 2)) : 0;
      row->setProperty(ROW_HOLD_MS_PROPERTY, holdMs);
      if (stands && !how.chip) noteLeaving(row, holdMs + support::motionMs(support::WINDOW_RESIZE_MS));
      slideRowHeight(owner, row, slide, false, how.full, holdMs, holdMs > 0 ? how.done : std::function<void()>{});
      if (slide) QObject::connect(slide, &QAbstractAnimation::finished, row, [row] { liftLeaveVeil(row); }, Qt::SingleShotConnection);
      return;
    }
    slideRowHeight(owner, row, slide, true, how.full);
    if (QLayout* l = host->layout()) l->activate();
    const bool settle = !how.chip;   // a chip's cloud rides the slide
    const QPixmap early = settle ? QPixmap() : picture(row);
    // Another effect set on the row while the gather waits deletes this one.
    QPointer<QGraphicsOpacityEffect> veil = veilBehindDust(row);
    QPointer<QWidget> w(row);
    QPointer<QVariantAnimation> own(slide);
    const int arrival = row->property(ARRIVAL).toInt() + 1;
    row->setProperty(ARRIVAL, arrival);
    const auto gather = [w, veil, early, own, how, arrival] {
      const auto lift = liftVeil(w, veil);
      if (!w || w->property(ARRIVAL).toInt() != arrival) return;
      if (how.stale && how.stale()) { lift(); return; }
      QWidget* under = w->parentWidget();
      if (QLayout* l = under ? under->layout() : nullptr) l->activate();
      const auto unveiled = [&w, &veil](const auto& take) {   // or it photographs the veil's nothing
        const bool ours = veil && w->graphicsEffect() == veil;
        if (ours) veil->setEnabled(false);
        const QPixmap shot = take(w.data());
        if (ours) veil->setEnabled(true);
        return shot;
      };
      QPixmap shot = early.isNull() ? unveiled([](QWidget* r) { return ctl::groupShot(r); }) : early;
      DisintegrateOverlay* fx = (shot.isNull() || !under) ? nullptr : rowCloud(under, w, shot, true, how.chip, how.pace);
      if (!fx) {
        if (!how.chip && under && !shot.isNull()) {   // poured out of the list's left edge, veiled until it lands
          const QPixmap whole = unveiled([](QWidget* r) { return edgeShot(r); });
          if (edgeIn(under, whole, QRect(w->mapTo(under, QPoint()), w->size()), lift, how.pace)) return;
        }
        lift();
        if (under && !shot.isNull()) modeFlight(under, w, shot, true, how.flightMs);
        return;
      }
      const auto follow = [fx, w, under] {
        if (w && under) fx->move(w->mapTo(under, QPoint()));
      };
      if (own) QObject::connect(own, &QVariantAnimation::valueChanged, fx, follow);
      if (QVariantAnimation* m = how.mover ? how.mover() : nullptr)
        QObject::connect(m, &QVariantAnimation::valueChanged, fx, follow);
      if (how.chip) QTimer::singleShot(support::motionMs(int(keywordChipClocks().dustMs * FILTER_DUST_VEIL_STOP)), w, lift);
      else QObject::connect(fx, &QObject::destroyed, w, lift);
    };
    // A cloud gathers once the slide has ended (raised mid-slide it formed where the row was passing), and only
    // once rows still leaving the window have gone; a pour has no picture until then.
    if (settle && slide)
      QObject::connect(slide, &QAbstractAnimation::finished, w, [w, gather] { whenSettled(w, gather); }, Qt::SingleShotConnection);
    else
      QTimer::singleShot(0, w, gather);
  }

  bool showDustRow(QWidget* row, bool show, RowDust how) {
    const QVariant headed = row->property(HEADED);
    if ((headed.isValid() ? headed.toBool() : !row->isHidden()) == show) return false;
    row->setProperty(HEADED, show);
    QWidget* host = row->parentWidget();
    how.quiet = how.quiet || !host || !host->isVisible() || support::motionReduced();
    if (!how.quiet) {
      how.full = show ? openHeight(row) : row->height();
      row->setProperty(OPEN_PX, row->hasHeightForWidth() ? row->heightForWidth(row->width()) : row->sizeHint().height());
      const auto stale = how.stale;
      how.stale = [row = QPointer<QWidget>(row), show, stale] {
        return !row || row->property(HEADED).toBool() != show || (stale && stale());
      };
    }
    slideOwn(row, show, how);
    return true;
  }

  // Hidden now, deleted later: a row can go from inside its own button's click.
  void removeDustRow(QWidget* row, RowDust how) {
    QWidget* host = row->parentWidget();
    if (how.quiet || !host || !host->isVisible() || support::motionReduced() || row->isHidden()) {
      row->hide();
      row->deleteLater();
      return;
    }
    showDustRow(row, false, how);
    QVariantAnimation* slide = ownSlide(row);
    if (!slide) {
      row->deleteLater();
      return;
    }
    QObject::connect(slide, &QVariantAnimation::finished, row, &QObject::deleteLater);
  }

}  // namespace stencil::gui
