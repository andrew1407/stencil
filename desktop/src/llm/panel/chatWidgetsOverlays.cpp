#include "chatWidgets.hpp"
#include "../../support/tip/tipFlight.hpp"
#include "chatSheets.hpp"
#include "../../support/skin/SkinLookStrategy.hpp"
#include "../../support/tip/tipContent.hpp"

#include <utility>

namespace stencil::gui {

  // Parented to the thumbnail: the filter dies with the row. `minGain` - the preview only opens when
  // it would be meaningfully BIGGER than the thumbnail already on screen.
  HoverPreview::HoverPreview(QLabel* thumb, QImage full,
                             QString caption) : QObject(thumb), thumb(thumb), full(std::move(full)), caption(std::move(caption)) {
    thumb->setAttribute(Qt::WA_Hover, true);
    thumb->installEventFilter(this);
  }

  bool HoverPreview::eventFilter(QObject* obj, QEvent* event) {
    // While the popup is up the whole app is watched (installed in show): switching window or app
    // never delivers the thumb a Leave, and a ToolTip window otherwise outlives its own window.
    if (popup) {
      const QEvent::Type t = event->type();
      if (t == QEvent::WindowDeactivate || t == QEvent::ApplicationDeactivate ||
          t == QEvent::Wheel) {
        // A wheel scrolls the thumb out from UNDER the cursor — no Leave either.
        hide();
      } else if (t == QEvent::MouseMove && thumb) {
        // Catch-all: the cursor is somewhere the thumb is not (another widget lit
        // its hover while the popup stayed — the missed-Leave family of bugs).
        const QRect r(thumb->mapToGlobal(QPoint(0, 0)), thumb->size());
        if (!r.contains(QCursor::pos())) hide();
      } else if ((t == QEvent::KeyPress || t == QEvent::KeyRelease) &&
                 static_cast<QKeyEvent*>(event)->key() == Qt::Key_Alt &&
                 !static_cast<QKeyEvent*>(event)->isAutoRepeat() && std::exchange(altSeen, t) != t) {
        show();   // re-measure for the Alt state — held doubles the glance; once a key, which passes here per ancestor
      }
    }
    if (obj != thumb) return false;
    if (event->type() == QEvent::Enter) show();
    else if (event->type() == QEvent::Leave || event->type() == QEvent::Hide) hide();
    return false;   // never consume — the row keeps its own behaviour
  }

  // It leaves as a tip does, back into its thumbnail (support/tip/tipFlight.hpp) (user report).
  void HoverPreview::hide() {
    if (popup) {
      if (popup->isVisible() && thumb && thumb->isVisible()) support::dismissTip(*popup, thumb);
      popup->deleteLater();
    }
    popup = nullptr;
    altSeen = QEvent::None;
    qApp->removeEventFilter(this);
  }

  void HoverPreview::show() {
    // An Alt re-measure plays no exit, but its new size arrives the way the first did (browser tips.js tipIn).
    if (popup) popup->deleteLater();
    popup = nullptr;
    qApp->removeEventFilter(this);
    if (full.isNull() || !thumb || !thumb->isVisible()) return;
    const QRect avail(thumb->window()->mapToGlobal(QPoint(0, 0)), thumb->window()->size());   // narrow.css: vw and vh
    // Alt HELD doubles the screen-fraction ceilings (browser .chat-thumb-preview-xl); never past the picture's own size.
    const int f = (QGuiApplication::queryKeyboardModifiers() & Qt::AltModifier) ? 2 : 1;
    const QSize cap(int(avail.width() * PREVIEW_SCREEN_W * f), int(avail.height() * PREVIEW_SCREEN_H * f));
    const QSize shown = (full.width() <= cap.width() && full.height() <= cap.height())
        ? full.size() : full.size().scaled(cap, Qt::KeepAspectRatio);
    const QPixmap onThumb = thumb->pixmap();
    const QSize thumbShown = onThumb.isNull() ? thumb->size() : (QSizeF(onThumb.size()) / onThumb.devicePixelRatio()).toSize();
    if (shown.width() <= thumbShown.width() && shown.height() <= thumbShown.height()) return;   // nothing to magnify
    popup = new QWidget(nullptr, Qt::ToolTip | Qt::FramelessWindowHint);
    popup->setObjectName(QStringLiteral("chatThumbPreview"));
    popup->setAttribute(Qt::WA_DeleteOnClose);
    popup->setAttribute(Qt::WA_ShowWithoutActivating);
    // See-through round its card's corners (a glass skin's card too): a window paints no sheet ground of its own.
    popup->setAttribute(Qt::WA_TranslucentBackground);
    popup->setStyleSheet(stencil::support::solidSheet(support::chatThumbPreviewSheet(currentPalette())));
    auto* card = new QFrame(popup);
    card->setObjectName(QStringLiteral("chatThumbPreviewCard"));
    (new QVBoxLayout(popup))->setContentsMargins(0, 0, 0, 0);
    popup->layout()->addWidget(card);
    auto* col = new QVBoxLayout(card);
    col->setContentsMargins(6, 6, 6, 6);
    col->setSpacing(4);
    auto* pic = new QLabel(card);
    pic->setPixmap(roundedPicture(full, shown, 6, popup->devicePixelRatioF()));   // narrow.css img: 6px corners
    col->addWidget(pic);
    if (!caption.isEmpty()) {
      auto* cap = makePlainLabel(caption, card);   // a filename — data
      cap->setMaximumWidth(shown.width());
      cap->setWordWrap(true);
      cap->setObjectName(QStringLiteral("chatThumbPreviewCap"));
      col->addWidget(cap);
    }
    popup->adjustSize();
    // magnifier.js wireThumbPreview: 10px over the thumbnail at its left, else under it, kept 8px inside the window.
    const QRect r(thumb->mapToGlobal(QPoint(0, 0)), thumb->size());
    const int w = popup->width(), h = popup->height();
    const int left = std::max(avail.left() + 8, std::min(r.left(), avail.right() + 1 - w - 8));
    const int above = r.top() - h - 10;
    const int top = above >= avail.top() + 8 ? above : std::min(r.bottom() + 1 + 10, avail.bottom() + 1 - h - 8);
    popup->move(left, std::max(avail.top() + 8, top));
    popup->show();
    support::revealTip(*popup, thumb);   // grown, poured or gathered out of the thumbnail, in every mode
    qApp->installEventFilter(this);   // removed in hide() — see eventFilter
  }

  TypingDots::TypingDots(QWidget* parent)
      : QWidget(parent), ticker(this, [this] {
          if (stepClock.isValid() && stepClock.elapsed() < DOT_STEP_MS) return;
          stepClock.start();
          phase = (phase + 1) % STEPS;
          update();
        }) {
    setFixedSize(DOT_SPAN * 3 + DOT_GAP * 2, DOT_SPAN + LIFT + 2);
    setAccessibleName(QObject::tr("Assistant is answering"));
    ticker.start();
  }

  void TypingDots::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    const QColor base = palette().color(QPalette::WindowText);
    for (int i = 0; i < 3; ++i) {
      // Each dot runs the same hop, a third of a cycle apart.
      const double t = ((phase + i * (STEPS / 3.0)) / STEPS) * 2 * M_PI;
      const double hop = std::max(0.0, std::sin(t));
      QColor c = base;
      c.setAlphaF(0.45 + 0.55 * hop);
      p.setBrush(c);
      p.drawEllipse(QPointF(DOT_SPAN / 2.0 + i * (DOT_SPAN + DOT_GAP), LIFT + DOT_SPAN / 2.0 - hop * LIFT),
                    DOT_SPAN / 2.0, DOT_SPAN / 2.0);
    }
  }

  ChatCardMore::ChatCardMore(QFrame* card, QToolButton* more, QScrollArea* scroll,
                             std::function<void()> moved,
                             std::function<QRect()> avoidRect) : QObject(card), card(card), more(more), scroll(scroll), moved(std::move(moved)), avoidRect(std::move(avoidRect)) {
    card->installEventFilter(this);
    more->installEventFilter(this);
    if (scroll) {
      // Scrolling moves the content under the viewport, so a button placed
      // against the old visible slice is stale the moment the view moves.
      if (auto* bar = scroll->verticalScrollBar())
        connect(bar, &QScrollBar::valueChanged, this, [this] { if (isShown()) place(); });
      scroll->viewport()->installEventFilter(this);
    }
  }

  void ChatCardMore::place() {
    placeChatCardMore(card, more, scroll, avoidRect ? avoidRect() : QRect());
    if (moved) moved();
  }

  bool ChatCardMore::eventFilter(QObject* obj, QEvent* event) {
    if (!card || !more) return QObject::eventFilter(obj, event);
    if (obj == card) {
      switch (event->type()) {
        case QEvent::Enter:
          // show FIRST, then place: placement is the authority on whether the button may appear at all (it
          // hides one that would be clipped), so showing after it would override its own refusal.
          more->show();
          place();
          break;
        case QEvent::Leave:
          scheduleHide();   // the button sits across a gap — give it a beat
          break;
        case QEvent::Move:
        case QEvent::Resize:
          if (isShown()) place();
          break;
        default:
          break;
      }
    } else if (scroll && obj == scroll->viewport() && event->type() == QEvent::Resize) {
      if (isShown()) place();
    } else if (obj == more) {
      // Any show/hide/move — including the ones the menu and the grace-hide
      // timer cause — re-tells the surface where the button is.
      switch (event->type()) {
        case QEvent::Show:
        case QEvent::Hide:
        case QEvent::Move:
        case QEvent::Resize:
          if (moved) moved();
          break;
        default:
          break;
      }
      // Hover lifts it 1px under an accent glow; leaving drops it back.
      if (event->type() == QEvent::Enter && support::skinTraits().hasHoverLift && !more->property("lifted").toBool()) {
        more->setProperty("lifted", true);
        more->move(more->x(), more->y() - 1);
        if (auto* fx = more->graphicsEffect()) fx->setEnabled(true);
      } else if (event->type() == QEvent::Leave) {
        if (more->property("lifted").toBool()) {
          more->setProperty("lifted", false);
          if (auto* fx = more->graphicsEffect()) fx->setEnabled(false);
          place();
        }
        scheduleHide();
      }
    }
    return QObject::eventFilter(obj, event);
  }

  void ChatCardMore::scheduleHide() {
    QPointer<ChatCardMore> self(this);
    QTimer::singleShot(220, this, [self] {
      // "chatMenuOpen" is set by showChatCardMenu while this card's menu is
      // up — the button must not vanish from under an open menu.
      if (!self || !self->card || !self->more ||
          self->card->property("chatMenuOpen").toBool())
        return;
      const QPoint p = QCursor::pos();
      const auto over = [&p](QWidget* w, int pad) {
        return w->isVisible() &&
               QRect(w->mapToGlobal(QPoint(0, 0)), w->size())
                   .adjusted(-pad, -pad, pad, pad)
                   .contains(p);
      };
      // A padded button rect covers the card→button gap: a slow cursor
      // mid-gap re-arms the check instead of losing the button.
      if (over(self->more, 14)) { self->scheduleHide(); return; }
      if (!over(self->card, 0)) self->more->hide();
    });
  }

}  // namespace stencil::gui
