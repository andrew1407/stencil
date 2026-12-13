// The Pairing window's folding sections: a body that comes and goes on the motion mode in force (rowDust),
// the window following it frame by frame, and the plain height slide a whole section shows and hides on.
// Browser twin: ui/pair/motion.js slideFold.
#include "FoldSection.hpp"
#include "PairDialog.hpp"
#include "rowDust.hpp"
#include "UnderlineTabBar.hpp"
#include "iconSet.hpp"
#include "../../support/easeWindowHeight.hpp"

#include <QDialog>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QVariantAnimation>
#include <QVBoxLayout>
#include <algorithm>

namespace stencil::gui {

  namespace {
    constexpr int CHEVRON_PX = 12;
    constexpr const char* SLIDE_NAME = "stencilFoldSlide";
    constexpr const char* HEADED = "stencilFoldOpen";   // where the widget is headed, not where it stands
    constexpr const char* ROW_SLIDE = "stencilRowDustSlide";   // rowDust.cpp's: the body's own slide
    constexpr const char* ENDS = "stencilFoldEnds";   // this fold's window height, then body height, at start and end; the window's centre; the tabs' start height

    // Its open height at the width its layout hands it, shown at nothing first when hidden.
    int openHeight(QWidget* w) {
      if (w->isHidden()) {
        w->setFixedHeight(0);
        w->setVisible(true);
        if (QLayout* l = w->parentWidget() ? w->parentWidget()->layout() : nullptr) l->activate();
      }
      const QLayout* l = w->layout();
      return l && l->hasHeightForWidth() ? l->totalHeightForWidth(w->width()) : w->sizeHint().height();
    }

    void release(QWidget* w, bool show) {
      w->setMinimumHeight(0);
      w->setMaximumHeight(QWIDGETSIZE_MAX);
      if (QLayout* l = w->layout()) { l->setEnabled(true); l->activate(); }
      w->setVisible(show);
    }

    void settleAt(QWidget* w, int h, QDialog* dlg, QTabWidget* tabs) {
      w->setFixedHeight(h);
      if (tabs) {
        tabs->currentWidget()->updateGeometry();
        support::hugTabPage(tabs);
      }
      support::relayout(dlg);
    }

    // The window as far from its start height to the end's as `h` is along its slide: a natural height read
    // per frame lags a frame across two layout levels and flicks the window 10px back (user report).
    void frame(QWidget* w, int h, QDialog* dlg, QTabWidget* tabs, const QVariantAnimation* a) {
      settleAt(w, h, dlg, tabs);
      const int from = a->startValue().toInt(), to = a->endValue().toInt();
      const double along = to == from ? 1.0 : double(h - from) / (to - from);
      const int startH = a->property("startH").toInt(), endH = a->property("endH").toInt();
      const int at = startH + qRound((endH - startH) * along);
      dlg->setFixedHeight(at);   // pinned through the slide: let go, the window took its layout's height
      support::setHeightAbout(dlg, at, a->property("midY").toInt());
    }
  }  // namespace

  FoldSection::FoldSection(QDialog* dlg, QTabWidget* tabs, QWidget* parent, const QString& title, const QString& prefix,
                           QWidget* trailing)
      : QObject(parent), dlg(dlg), tabs(tabs), trailing(trailing) {
    parent->setSizePolicy(parent->sizePolicy().horizontalPolicy(), QSizePolicy::Fixed);   // the page's spare px stay out (a hop down)
    headRow = new QWidget(parent);
    headRow->setObjectName(prefix + QStringLiteral("Head"));
    headRow->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);   // a shutting body's room never stretches it
    headRow->setCursor(Qt::PointingHandCursor);
    headRow->setFocusPolicy(Qt::TabFocus);
    headRow->setAccessibleName(title);
    auto* line = new QHBoxLayout(headRow);
    line->setContentsMargins(0, 4, 0, 0);
    line->setSpacing(6);
    chevron = new QLabel(headRow);
    chevron->setObjectName(prefix + QStringLiteral("Chevron"));
    countLabel = new QLabel(headRow);
    countLabel->setObjectName(prefix + QStringLiteral("Count"));
    for (QLabel* l : {chevron, modalSectionLabel(title, headRow), countLabel}) {
      l->setAttribute(Qt::WA_TransparentForMouseEvents);
      line->addWidget(l);
    }
    line->addStretch(1);
    if (trailing) {
      trailing->setParent(headRow);
      line->addWidget(trailing);
    }
    headRow->installEventFilter(this);
    bodyBox = new QWidget(parent);
    bodyColumn = new QVBoxLayout(bodyBox);
    bodyColumn->setContentsMargins(0, 6, 0, 0);   // the gap under the header folds with the body
    bodyColumn->setSpacing(0);
    setOpen(false);   // every opening of its window starts shut (user report); the user unfolds what they need
  }

  void FoldSection::setOpen(bool on) {
    open = on;
    headRow->setProperty("expanded", on);
    headRow->ensurePolished();
    const QColor ink = countLabel->palette().color(QPalette::WindowText);
    const QIcon mark = themedIcon(on ? QStringLiteral("chevron-down") : QStringLiteral("chevron-right"), ink, CHEVRON_PX);
    chevron->setPixmap(mark.pixmap(QSize(CHEVRON_PX, CHEVRON_PX), chevron->devicePixelRatioF()));
    if (!dlg) return;
    RowDust how = PairDialog::rowMotion(dlg, tabs);
    how.quiet = !dlg->isVisible();
    how.mover = {};
    if (on) how.pace = OPEN_PACE;
    // The window goes as far along to its end as the body has: a natural height read per frame ran 10px over and
    // flicked it the wrong way as a fold began (user report). The slide keeps its first step, so the ends ride on the body.
    const QRect geo = dlg->geometry();
    const int from = bodyBox->isHidden() ? 0 : bodyBox->height(), full = bodyBox->sizeHint().height();
    bodyBox->setProperty(ENDS, QVariantList{geo.height(), geo.height() + (on ? full - from : -std::min(from, full)), from,
                                            on ? full : 0, geo.y() + geo.height() / 2, tabs ? tabs->height() : 0});
    const auto step = how.step, done = how.done;
    how.step = [step, d = QPointer<QDialog>(dlg), b = QPointer<QWidget>(bodyBox), t = QPointer<QTabWidget>(tabs)] {
      if (step) step();
      const QVariantAnimation* run = b ? b->findChild<QVariantAnimation*>(QLatin1String(ROW_SLIDE), Qt::FindDirectChildrenOnly) : nullptr;
      if (!d || !run || run->state() != QAbstractAnimation::Running) return;   // a held slot's setup is no frame
      const QVariantList e = b->property(ENDS).toList();
      const int from = e[2].toInt(), to = e[3].toInt(), startH = e[0].toInt();
      const double along = to == from ? 1.0 : std::clamp(double((b->isHidden() ? 0 : b->height()) - from) / (to - from), 0.0, 1.0);
      const int at = startH + qRound((e[1].toInt() - startH) * along);
      if (t) t->setFixedHeight(e[5].toInt() + at - startH);   // the page's own hint ran a frame behind (user report)
      if (QLayout* l = d->layout()) l->setSizeConstraint(QLayout::SetNoConstraint);
      d->setFixedHeight(at);
      support::setHeightAbout(d, at, e[4].toInt());
      support::relayout(d);   // the section's own height, queued, came a few ms after the window's
    };
    // Also called as a held close's slot starts folding (rowDust `started`): the window stays pinned until it ends.
    how.done = [done, d = QPointer<QDialog>(dlg), b = QPointer<QWidget>(bodyBox)] {
      const QVariantAnimation* run = b ? b->findChild<QVariantAnimation*>(QLatin1String(ROW_SLIDE), Qt::FindDirectChildrenOnly) : nullptr;
      if (run && run->currentTime() < run->duration()) return;   // only starting: the refit ran here and fought the frames
      if (QLayout* l = d ? d->layout() : nullptr) l->setSizeConstraint(QLayout::SetDefaultConstraint);
      if (d) { d->setMinimumHeight(0); d->setMaximumHeight(QWIDGETSIZE_MAX); }
      if (done) done();
    };
    if (!showDustRow(bodyBox, on, how) || !dlg->isVisible()) return;
    if (support::motionReduced()) return PairDialog::fitToPage(dlg, tabs, false);
    bodyBox->setFixedHeight(from);   // the slide stands a turn at its end first: painted, it crushed its header (user report)
    if (QLayout* l = bodyBox->parentWidget()->layout()) l->activate();
  }

  // A click or Space / Enter on the header folds the body; the trailing control's own presses, and a
  // disabled one's that fall through to the header, fold nothing.
  bool FoldSection::eventFilter(QObject* watched, QEvent* event) {
    if (watched != headRow) return QObject::eventFilter(watched, event);
    const bool mouse = event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseButtonRelease;
    const QPoint at = mouse ? static_cast<QMouseEvent*>(event)->position().toPoint() : QPoint();
    if (trailing && ((mouse && trailing->geometry().contains(at)) || (event->type() == QEvent::KeyPress && trailing->hasFocus())))
      return false;
    const bool click = event->type() == QEvent::MouseButtonRelease &&
                       static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton && headRow->rect().contains(at);
    const int key = event->type() == QEvent::KeyPress ? static_cast<QKeyEvent*>(event)->key() : 0;
    if (!click && key != Qt::Key_Space && key != Qt::Key_Return && key != Qt::Key_Enter) return false;
    setOpen(!open);
    return true;
  }

  bool FoldSection::sliding(const QWidget* dlg) {
    for (const QVariantAnimation* a : dlg->findChildren<QVariantAnimation*>(QLatin1String(SLIDE_NAME)))
      if (a->state() == QAbstractAnimation::Running) return true;
    return false;
  }

  // While it slides the content keeps its open layout and the widget's edge cuts it; the window's own
  // height ease stands down, since this slide moves the window itself.
  bool FoldSection::slide(QWidget* w, bool show, QDialog* dlg, QTabWidget* tabs) {
    const QVariant headed = w->property(HEADED);
    if ((headed.isValid() ? headed.toBool() : !w->isHidden()) == show) return false;
    w->setProperty(HEADED, show);
    auto* anim = w->findChild<QVariantAnimation*>(QLatin1String(SLIDE_NAME), Qt::FindDirectChildrenOnly);
    if (!dlg->isVisible() || !w->parentWidget() || !w->parentWidget()->isVisible() || support::motionReduced()) {
      // Run to its end, never stopped: only `finished` lets go of the window height a slide holds.
      if (anim && anim->state() == QAbstractAnimation::Running) anim->setCurrentTime(anim->duration());
      release(w, show);
      if (dlg->isVisible()) PairDialog::fitToPage(dlg, tabs, false);
      return true;
    }
    if (auto* ease = dlg->findChild<QVariantAnimation*>(QLatin1String(support::WINDOW_HEIGHT_EASE), Qt::FindDirectChildrenOnly))
      ease->stop();
    // Measured with the window held at its height: showing the body to measure it let the window take the
    // open height at once, and the slide then started from a jump (user report).
    const QRect geo = dlg->geometry();
    if (QLayout* l = dlg->layout()) l->setSizeConstraint(QLayout::SetNoConstraint);
    dlg->setFixedHeight(geo.height());
    const int from = w->isHidden() ? 0 : w->height();
    const int full = openHeight(w);
    // The window ends as far off its start as the body's content: an open body stands taller than its content
    // by the window's slack, which a close gives back; the slide's end refits exactly.
    const int endH = geo.height() + (show ? full - from : -std::min(from, full));
    if (!anim) {
      anim = new QVariantAnimation(w);
      anim->setObjectName(QLatin1String(SLIDE_NAME));
      anim->setEasingCurve(QEasingCurve::OutCubic);
      QPointer<QDialog> d(dlg);
      QPointer<QTabWidget> t(tabs);
      QObject::connect(anim, &QVariantAnimation::valueChanged, w, [w, anim, d, t](const QVariant& v) {
        if (d) frame(w, v.toInt(), d, t, anim);
      });
      QObject::connect(anim, &QVariantAnimation::finished, w, [w, d, t] {
        release(w, w->property(HEADED).toBool());
        if (!d) return;
        d->setMinimumHeight(0); d->setMaximumHeight(QWIDGETSIZE_MAX);
        if (QLayout* l = d->layout()) l->setSizeConstraint(QLayout::SetDefaultConstraint);
        PairDialog::fitToPage(d, t, false);
      });
    }
    anim->stop();
    if (QLayout* l = w->layout()) {
      l->setEnabled(false);
      l->setGeometry(QRect(0, 0, w->width(), full));
    }
    anim->setProperty("midY", geo.y() + geo.height() / 2);
    anim->setProperty("startH", geo.height());
    anim->setProperty("endH", endH);
    anim->setDuration(support::motionMs(FOLD_MS));
    anim->setStartValue(from);
    anim->setEndValue(show ? full : 0);
    anim->start();
    return true;
  }

}  // namespace stencil::gui
