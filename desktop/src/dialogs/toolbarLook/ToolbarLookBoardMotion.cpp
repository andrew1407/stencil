#include "ToolbarLookBoard.hpp"
#include "../../support/control/FlowLayout.hpp"
#include "motionPrefs.hpp"

#include <QApplication>
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QHash>
#include <QLabel>
#include <QPointer>
#include <QPropertyAnimation>
#include <QStyle>
#include <QTimer>
#include <algorithm>

// The others sliding aside as the drag's gap moves: each item glides within its row, each section on the
// board, from where it stood to where it now stands. Browser twin: ui/toolbarLook/boardSlot.js slide.
namespace stencil::gui {

  namespace {
    constexpr int SLIDE_MS = 160;   // ms, browser boardSlot.js SLIDE_MS
    constexpr int FADE_MS = 150;    // ms, browser board.js FADE_MS
    constexpr const char* SLIDE_NAME = "tlSlide";

    void collect(FlowLayout* lay, QWidget* skip, QList<QWidget*>& out) {
      for (int i = 0; lay && i < lay->count(); ++i)
        if (QWidget* w = lay->itemAt(i)->widget(); w && w != skip && !w->isHidden()) out << w;
    }
  }  // namespace

  QList<QWidget*> ToolbarLookBoard::movers() const {
    QList<QWidget*> out;
    collect(flow, gap.data(), out);
    for (QWidget* row : findChildren<QWidget*>("tlItems")) collect(dynamic_cast<FlowLayout*>(row->layout()), gap.data(), out);
    return out;
  }

  void ToolbarLookBoard::settle() {
    QApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
    flow->activate();
    for (QWidget* row : findChildren<QWidget*>("tlItems")) {
      if (QLayout* col = row->parentWidget() ? row->parentWidget()->layout() : nullptr) col->activate();
      if (QLayout* lay = row->layout()) lay->activate();
    }
  }

  void ToolbarLookBoard::slide(const std::function<void()>& mutate) {
    if (support::motionReduced()) { mutate(); return; }
    QHash<QWidget*, QPoint> was;
    for (QWidget* w : movers()) {
      was.insert(w, w->pos());
      for (auto* old : w->findChildren<QPropertyAnimation*>(SLIDE_NAME, Qt::FindDirectChildrenOnly)) old->stop();   // deletes itself
      w->setProperty(FLOW_HELD, false);   // a newer move's glide takes over from where this one stands
    }
    mutate();
    settle();
    for (QWidget* w : movers()) {
      const auto from = was.constFind(w);
      if (from == was.cend() || *from == w->pos()) continue;
      const QPoint to = w->pos();
      w->setProperty(FLOW_HELD, true);
      w->move(*from);
      auto* glide = new QPropertyAnimation(w, "pos", w);
      glide->setObjectName(SLIDE_NAME);
      glide->setDuration(support::motionMs(SLIDE_MS));
      glide->setEasingCurve(QEasingCurve::OutCubic);
      glide->setStartValue(*from);
      glide->setEndValue(to);
      connect(glide, &QAbstractAnimation::finished, w, [w] { w->setProperty(FLOW_HELD, false); });
      glide->start(QAbstractAnimation::DeleteWhenStopped);
    }
  }

  // The standing sections and items take the layout's state; only `toggled` (an item's or section's id) eases there.
  void ToolbarLookBoard::restyle(const QString& toggled) {
    for (QWidget* frame : findChildren<QWidget*>("tlSection")) {
      const QString secId = frame->property("tlSectionId").toString();
      const support::ToolbarLayoutSection* sec = sectionData(secId);
      if (!sec || !frame->isVisibleTo(this)) continue;
      frame->setProperty("off", sec->hidden);
      for (QWidget* chip : frame->findChildren<QWidget*>())
        if (chip->property("tlHead").toBool()) chip->setAttribute(Qt::WA_TransparentForMouseEvents, sec->hidden);
      frame->style()->unpolish(frame);
      frame->style()->polish(frame);
      if (auto* title = frame->findChild<QLabel*>("tlSectionTitle")) {
        QFont f = title->font();
        f.setStrikeOut(sec->hidden);
        title->setFont(f);
      }
      ease(frame, sec->hidden ? SECTION_OFF_OPACITY : 1.0, secId == toggled);
      for (QWidget* b : frame->findChildren<QWidget*>("tlItem")) {
        const QString id = b->property("tlItemId").toString();
        const auto it = std::find_if(sec->items.begin(), sec->items.end(), [&](const auto& i) { return i.id == id; });
        if (it == sec->items.end()) continue;
        // Only the ones the toggle changed are re-inked: a click re-wore every icon on the board.
        const bool off = it->hidden || sec->hidden, worn = b->property("off").toBool() == off;
        if (!worn || (b->cursor().shape() == Qt::OpenHandCursor) != sec->hidden) wearState(b, off, sec->hidden);
        // A hidden section fades as a whole; its own toggle, or a double click, eases its icons too.
        ease(b, it->hidden && !sec->hidden ? ITEM_OFF_OPACITY : 1.0, id == toggled || secId == toggled);
      }
    }
  }

  // To `to` opacity, gliding when `animate` and motion is on; at full opacity the effect goes, as nothing is faded.
  void ToolbarLookBoard::ease(QWidget* w, double to, bool animate) {
    auto* fx = qobject_cast<QGraphicsOpacityEffect*>(w->graphicsEffect());
    for (auto* old : fx ? fx->findChildren<QPropertyAnimation*>() : QList<QPropertyAnimation*>()) old->stop();
    const double from = fx ? fx->opacity() : 1.0;
    if (!animate || support::motionReduced() || qFuzzyCompare(from, to)) {
      if (to >= 1.0) w->setGraphicsEffect(nullptr);
      else if (fx) fx->setOpacity(to);
      else {
        fx = new QGraphicsOpacityEffect(w);
        fx->setOpacity(to);
        w->setGraphicsEffect(fx);
      }
      return;
    }
    if (!fx) {
      fx = new QGraphicsOpacityEffect(w);
      fx->setOpacity(from);
      w->setGraphicsEffect(fx);
    }
    auto* glide = new QPropertyAnimation(fx, "opacity", fx);
    glide->setDuration(support::motionMs(FADE_MS));
    glide->setEasingCurve(QEasingCurve::OutCubic);
    glide->setStartValue(from);
    glide->setEndValue(to);
    if (to >= 1.0)   // dropped a turn later: the effect owns the animation that is finishing
      connect(glide, &QAbstractAnimation::finished, w, [guard = QPointer<QWidget>(w)] {
        QTimer::singleShot(0, guard, [guard] { if (guard) guard->setGraphicsEffect(nullptr); });
      });
    glide->start(QAbstractAnimation::DeleteWhenStopped);
  }

}  // namespace stencil::gui
