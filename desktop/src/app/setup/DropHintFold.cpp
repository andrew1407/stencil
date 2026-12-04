#include "DropHintFold.hpp"
#include "motionPrefs.hpp"
#include "tune/motionSpeed.hpp"
#include "uiTimings.hpp"

#include <QEasingCurve>
#include <QGraphicsOpacityEffect>
#include <QLabel>
#include <QLayout>
#include <QResizeEvent>
#include <algorithm>
#include <cmath>

namespace stencil::gui {

  namespace {
    constexpr int BOX_MS = 300;    // frame.css: height, padding and border close over 300ms…
    constexpr int FADE_MS = 220;   // …while the opacity goes in 220ms, both css `ease`
    constexpr int UNBOUNDED = 100000;   // px, a width no hint wraps at: one line's height

    double cssEase(double t) {
      static const QEasingCurve curve = support::cubicBezier(0.25, 0.1, 0.25, 1.0);
      return curve.valueForProgress(std::clamp(t, 0.0, 1.0));
    }
  }  // namespace

  DropHintFold::DropHintFold(QWidget* hint, QLabel* text, QWidget* slot, std::function<bool()> hasImage)
      : QObject(slot), hint(hint), text(text), slot(slot), hasImage(std::move(hasImage)) {
    slot->installEventFilter(this);
    text->installEventFilter(this);   // a skin's sheet lands its face after the words: measure again then
    refresh();
  }

  // The label's share of the slot: the slot less the hint's margins (the bulb rides inline, in the words).
  int DropHintFold::textWidth() const {
    const QMargins m = hint->layout()->contentsMargins() + hint->contentsMargins();
    return std::max(1, slot->width() - m.left() - m.right());
  }

  // The height the hint's own layout gives it at the slot's width.
  int DropHintFold::naturalHeight() const {
    QLayout* lay = hint->layout();
    return lay->hasHeightForWidth() ? lay->totalHeightForWidth(slot->width()) : lay->totalSizeHint().height();
  }

  // dropHintFit.js hintOverflows: the wrapped words past two one-line heights, a pixel of slack.
  bool DropHintFold::fits() const {
    const int one = text->heightForWidth(UNBOUNDED);
    return one <= 0 || text->heightForWidth(textWidth()) <= MAX_LINES * one + 1;
  }

  void DropHintFold::refresh() {
    const bool open = hasImage && hasImage();
    // An open or a clear swaps the hint for the read-out in one beat: a fold still closing grew the canvas after an
    // arrival had measured it, and the poured picture jumped as it landed.
    const bool swapped = open != wasOpen;
    wasOpen = open;
    if (open && !want && !tick.isActive()) return;   // folded under a picture: nothing to measure until it clears
    const bool fit = fits();
    // Past two lines it keeps the room it last stood whole in; before any width, one line's (a bare width wraps tall).
    if (room == 0 || slot->width() <= 0) room = hint->layout()->totalHeightForWidth(UNBOUNDED);
    else if (fit) room = naturalHeight();
    const bool next = fit && !open;
    if (next != want) {
      want = next;
      boxFrom = box;
      fadeFrom = fade;
      clock.start();
      if (support::motionReduced() || !slot->isVisible() || swapped) {
        tick.stop();
        box = fade = want ? 1 : 0;
      } else {
        tick.start();
      }
    }
    apply(box, fade);
  }

  void DropHintFold::step() {
    const double ms = double(support::motionElapsed(clock.elapsed()));
    const double to = want ? 1 : 0;
    box = boxFrom + (to - boxFrom) * cssEase(ms / BOX_MS);
    fade = fadeFrom + (to - fadeFrom) * cssEase(ms / FADE_MS);
    if (ms >= BOX_MS) {
      tick.stop();
      box = fade = to;
    }
    apply(box, fade);
  }

  bool DropHintFold::eventFilter(QObject* watched, QEvent* e) {
    const bool restyled = watched == text && (e->type() == QEvent::FontChange || e->type() == QEvent::StyleChange);
    // The fold's own steps resize the slot's height: only a new width can re-wrap the words.
    const bool rewidened = watched == slot && e->type() == QEvent::Resize
        && static_cast<QResizeEvent*>(e)->oldSize().width() != slot->width();
    if (rewidened || restyled) refresh();
    return QObject::eventFilter(watched, e);
  }

  // frame.css: the hint's box and its margin-top close together, and the canvas above grows into them.
  void DropHintFold::apply(double boxAt, double fadeAt) {
    const int tall = int(std::lround(room * boxAt));
    if (slot->minimumHeight() != tall || slot->maximumHeight() != tall) {
      slot->setFixedHeight(tall);
      // A fold that lands at once lays its column out now (the foot, then the column, never the window's own), so a
      // fit that follows (an open's) sees the canvas grown.
      QWidget* foot = slot->parentWidget();
      if (!tick.isActive() && foot && foot->parentWidget())
        for (QWidget* up : {foot, foot->parentWidget()})
          if (up->layout()) up->layout()->activate();
    }
    hint->setGeometry(0, 0, slot->width(), room);
    hint->setVisible(boxAt > 0);
    auto* veil = qobject_cast<QGraphicsOpacityEffect*>(hint->graphicsEffect());
    if (fadeAt >= 1.0) {
      if (veil) hint->setGraphicsEffect(nullptr);
      return;
    }
    if (!veil) hint->setGraphicsEffect(veil = new QGraphicsOpacityEffect(hint));
    veil->setOpacity(fadeAt);
  }

}  // namespace stencil::gui
