// PairInviteCards (PairInviteCards.hpp): the hint that stands in for the cards, the scrolling column of invite
// cards, and New invite over them. A card comes and goes on the pairing windows' row motion (rowDust.hpp).
// Browser twin: ui/pair/invites.js.
#include "PairInviteCards.hpp"
#include "iconSpin.hpp"
#include "tipContent.hpp"
#include "PairConfig.hpp"
#include "../../../support/control/reveal/modeGhost.hpp"

#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QStyleOptionButton>
#include <QTimer>
#include <QVariantAnimation>
#include <QVBoxLayout>
#include <utility>

namespace stencil::gui {

  namespace {
    // QPushButton::sizeHint's sum for `text` beside the button's icon, whatever text it wears now.
    int widthWith(const QPushButton* b, const QString& text) {
      QStyleOptionButton opt;
      opt.initFrom(b);
      opt.text = text;
      opt.icon = b->icon();
      opt.iconSize = b->iconSize();
      const QSize words = text.isEmpty() ? QSize() : b->fontMetrics().size(Qt::TextShowMnemonic, text);
      const QSize content(opt.iconSize.width() + 4 + words.width(), std::max(opt.iconSize.height(), words.height()));
      return b->style()->sizeFromContents(QStyle::CT_PushButton, &opt, content, b).width();
    }
  }  // namespace

  // The section's header carries New invite at its right, the browser's .pair-section-row.
  void PairInviteCards::build(QTabWidget* tabs, QWidget* tab, QVBoxLayout* v) {
    this->tabs = tabs;
    inviteBtn = new QPushButton(PairDialog::tr("New invite"), tab);
    inviteBtn->setObjectName(QStringLiteral("pairInvite"));
    makeModalCta(inviteBtn, QStringLiteral("plus"));
    setTipBase(inviteBtn, PairDialog::tr("Copies a new invite code for one more guest"));
    connect(inviteBtn, &QPushButton::clicked, this, [this] { support::spinIconOnce(inviteBtn); mintInvite(0); });
    auto* head = new QHBoxLayout;
    head->setContentsMargins(0, 0, 0, 6);
    head->addWidget(modalSectionLabel(PairDialog::tr("Guests by code"), tab), 0, Qt::AlignVCenter);
    head->addStretch(1);
    head->addWidget(inviteBtn, 0, Qt::AlignVCenter);
    v->addLayout(head);
    guestsHint = new QLabel(PairDialog::tr("Make an invite, send it, then paste the guest's answer here."), tab);
    guestsHint->setObjectName(QStringLiteral("pairGuestsHint"));
    guestsHint->setWordWrap(true);
    // The hint and the cards swap in one column with no gap between, as the browser's .pair-empty.
    auto* guests = new QVBoxLayout;
    guests->setContentsMargins(0, 0, 0, 0);
    guests->setSpacing(0);
    guests->addWidget(guestsHint);
    cardsRow = new QWidget(tab);
    auto* row = new QVBoxLayout(cardsRow);
    row->setContentsMargins(0, 0, 0, 0);
    cardScroll = new QScrollArea(cardsRow);
    cardScroll->setObjectName(QStringLiteral("pairInviteScroll"));
    cardScroll->setFrameShape(QFrame::NoFrame);
    cardScroll->setWidgetResizable(true);
    cardScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    cardScroll->viewport()->setAutoFillBackground(false);
    auto* holder = new QWidget(cardScroll);
    holder->setAutoFillBackground(false);
    cardList = new QVBoxLayout(holder);
    cardList->setContentsMargins(0, 0, 0, 0);
    cardList->setSpacing(0);   // each slot carries the gap above it
    cardScroll->setWidget(holder);
    holder->installEventFilter(this);
    row->addWidget(cardScroll);
    cardsRow->hide();
    guests->addWidget(cardsRow);
    v->addLayout(guests);
  }

  // The last card leaves with its list; any other on its own, the gap between it and its neighbour
  // going with it (the first hands the gap under it to the card that becomes first).
  void PairInviteCards::removeCard(int guest) {
    for (int i = 0; i < cards.size(); ++i) {
      if (cards[i].guest != guest) continue;
      QWidget* slot = cards.takeAt(i).slot;
      if (cards.isEmpty()) {
        syncGuests();
        RowDust quiet;
        quiet.quiet = true;
        removeDustRow(slot, quiet);
      } else {
        if (i == 0) {
          slot->layout()->setContentsMargins(0, 0, 0, CARD_GAP);
          cards.first().slot->layout()->setContentsMargins(0, 0, 0, 0);
        }
        removeDustRow(slot, hooks.motion());
      }
      break;
    }
    sizeCards();
  }

  void PairInviteCards::dropCards() {
    while (!cards.isEmpty()) removeCard(cards.first().guest);
  }

  // One refit once every row's slide has ended, a turn later: each slide's own refit raced the other's and the
  // last to land, measured mid-way, left the window a pixel off its natural height.
  void PairInviteCards::settleAfterSlides(const QList<QWidget*>& rows) {
    const auto running = [rows] {
      for (QWidget* r : rows)
        if (auto* a = r->findChild<QVariantAnimation*>(QStringLiteral("stencilRowDustSlide"), Qt::FindDirectChildrenOnly))
          if (a->state() == QAbstractAnimation::Running) return a;
      return static_cast<QVariantAnimation*>(nullptr);
    };
    if (QVariantAnimation* a = running())
      connect(a, &QAbstractAnimation::finished, this, [this, rows] { settleAfterSlides(rows); }, Qt::SingleShotConnection);
    else
      QTimer::singleShot(0, this, [this] { PairDialog::fitToPage(dlg, tabs); });
  }

  // The empty line stands in for the cards: it leaves as the first arrives, and forms as the last goes.
  bool PairInviteCards::syncGuests() {
    const RowDust how = hooks.motion();
    // The hint forms inside the last card's fold refit, so the window is measured with the card shut and the hint
    // open and both slide together; sooner the window grew, later it left a gap (user reports).
    RowDust leave = how;
    leave.done = [this, done = how.done] {
      if (cards.isEmpty() && showDustRow(guestsHint, true, hooks.motion()))   // a turn on, once both slides run
        QTimer::singleShot(0, this, [this] { settleAfterSlides({guestsHint, cardsRow}); });
      if (done) done();
    };
    if (cards.isEmpty() && showDustRow(cardsRow, false, leave)) {
      if (cardsRow->property(ROW_HOLD_MS_PROPERTY).toInt() <= 0 && showDustRow(guestsHint, true, hooks.motion())) PairDialog::fitToPage(dlg, tabs);
      return true;
    }
    // Leaving as the first card arrives, the hint folds beside it rather than holding its place: held, it
    // shut after the card had landed and lifted the card under its poured picture.
    RowDust beside = how;
    beside.holdSlot = cards.isEmpty();
    const bool hint = showDustRow(guestsHint, cards.isEmpty(), beside);
    return showDustRow(cardsRow, !cards.isEmpty(), how) || hint;
  }

  // Leaving slots still count while they slide: the list shrinks with them.
  int PairInviteCards::cardsHeight() const {
    const int one = cards.first().box->sizeHint().height();
    return std::min(cardList->sizeHint().height(), int(one * CARDS_SHOWN) + 2 * CARD_GAP);
  }

  // Decided by the room the row has, never the platform: every shown button's words, or none.
  void PairInviteCards::fitCardButtons() {
    for (InviteCard& c : cards) {
      QList<QPushButton*> row{c.letIn, c.again, c.renew, c.cancel};
      if (auto* paste = c.box->findChild<QPushButton*>(QStringLiteral("pairPasteAnswer"))) row.insert(1, paste);
      int need = 0, shown = 0;
      for (QPushButton* b : row) {
        // As tall as New invite in the header above, as the browser's buttons all stand alike.
        if (inviteBtn->height() > 0) b->setMaximumHeight(inviteBtn->height());
        b->setMinimumWidth(widthWith(b, QString()));   // the window may narrow past the words
        if (b->isHidden()) continue;
        need += widthWith(b, b->property(PairDialog::FULL_TEXT_PROPERTY).toString()) + (shown++ ? std::max(0, c.buttons->spacing()) : 0);
      }
      const int room = c.buttons->geometry().width();
      const bool words = room <= 0 || need <= room;
      for (QPushButton* b : row) b->setText(words ? b->property(PairDialog::FULL_TEXT_PROPERTY).toString() : QString());
    }
  }

  void PairInviteCards::sizeCards() {
    fitCardButtons();
    if (cards.isEmpty()) return;
    cardScroll->setFixedHeight(cardsHeight());
    cardsRow->updateGeometry();   // two levels up: the page's hint lags otherwise (desktop-qt.md)
  }

  // A card's hint moves after it was measured (the skin's font reaches it when the window is first
  // polished): the column refits once its layout has settled, only when its height would change.
  bool PairInviteCards::eventFilter(QObject* watched, QEvent* event) {
    if (event->type() == QEvent::Resize && watched->objectName() == QLatin1String("pairInviteCard")) fitCardButtons();
    if (event->type() == QEvent::LayoutRequest && watched == cardScroll->widget() && !refitQueued) {
      refitQueued = true;
      QTimer::singleShot(0, this, [this] {
        refitQueued = false;
        if (cards.isEmpty() || cardsHeight() == cardScroll->height()) return;
        sizeCards();
        PairDialog::fitToPage(dlg, tabs);
      });
    }
    return QObject::eventFilter(watched, event);
  }

  bool PairInviteCards::sync(bool hosting) {
    bool moved = false;
    if (!hosting && !cards.isEmpty()) {
      dropCards();
      moved = true;
    }
    const QString fresh = stencil::net::pair::newGuestAccess();
    for (InviteCard& c : cards) {
      if (c.phase == Phase::WAITING && hooks.inviteOpen && !hooks.inviteOpen(c.id)) {
        setPhase(c, Phase::WITHDRAWN, PairDialog::tr("This invite expired"));
        moved = true;
      }
      // A waiting card the user left alone takes Settings' default in force (browser invites.js followDefault).
      if (c.phase != Phase::WAITING || c.access->property(PairDialog::ACCESS_CHOSEN_PROPERTY).toBool() || c.access->currentData() == fresh) continue;
      c.access->setCurrentIndex(qMax(0, c.access->findData(fresh)));
      if (hooks.setInviteAccess) hooks.setInviteAccess(c.id, fresh);
    }
    return moved;
  }

  void PairInviteCards::withdrawAll() {
    const QList<InviteCard> open = std::exchange(cards, {});
    if (hooks.cancelInvite)
      for (const InviteCard& c : open) hooks.cancelInvite(c.id);
  }

}  // namespace stencil::gui
