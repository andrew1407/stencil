// The Host page's guests: New invite copies a code and opens a card for that guest — their answer,
// Let in, the code again, Cancel. A card whose invite expired or was spent on a failed connection
// offers a new invite for the same guest (contracts/pair §8). Browser twin: ui/pair/invites.js.
#include "PairDialog.hpp"
#include "PairConfig.hpp"
#include "iconSpin.hpp"
#include "tipContent.hpp"

#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QScrollArea>
#include <QTimer>
#include <QVBoxLayout>
#include <utility>

namespace stencil::gui {

  namespace {
    // Its words are kept as FULL_TEXT and its name: a card too narrow for them shows the glyph alone.
    QPushButton* cardButton(const QString& text, const char* name, const char* icon, const QString& tip, QWidget* parent) {
      auto* b = new QPushButton(text, parent);
      b->setObjectName(QLatin1String(name));
      b->setAutoDefault(false);   // Return in the answer is Let in alone (PairDialog's constructor)
      b->setProperty(PairDialog::FULL_TEXT_PROPERTY, text);
      b->setAccessibleName(text);
      setTipBase(b, tip);
      makeModalCta(b, QLatin1String(icon));
      return b;
    }
  }  // namespace

  PairDialog::~PairDialog() {
    closing = true;   // each withdrawal below is the controller's `changed`: a window going re-reads nothing for it
    const QList<InviteCard> open = std::exchange(cards, {});
    if (h.cancelInvite)
      for (const InviteCard& c : open) h.cancelInvite(c.id);
    // A closed window keeps nothing (user report): an answer still waiting on its host is withdrawn too.
    if (joinWaiting && h.leave) h.leave();
  }

  void PairDialog::mintInvite(int guest) {
    if (!h.invite) return;
    QPointer<PairDialog> self(this);
    minting = true;
    refresh();
    say(tr("Gathering this machine's addresses…"));
    // An invite still gathering when the window closed has no card to be answered on.
    h.invite([self, guest, cancel = h.cancelInvite](bool ok, int id, QString result) {
      if (!self) {
        if (ok && cancel) cancel(id);
        return;
      }
      self->minting = false;
      if (ok) {
        guest ? self->renewCard(guest, id, result) : self->addCard(id, result);
        self->copyText(result, tr("Invite code"));
      }
      if (ok) self->tell(tr("Invite code copied — send it to the guest, then paste their answer"));
      else self->say(result, true);
      self->refresh();
    });
  }

  void PairDialog::addCard(int id, const QString& code) {
    InviteCard c;
    c.guest = ++guestNumber;
    c.slot = new QWidget(cardScroll->widget());
    auto* slot = new QVBoxLayout(c.slot);
    slot->setContentsMargins(0, cards.isEmpty() ? 0 : CARD_GAP, 0, 0);
    c.box = new QFrame(c.slot);
    c.box->setObjectName(QStringLiteral("pairInviteCard"));
    c.box->installEventFilter(this);   // its buttons drop their words when it narrows
    slot->addWidget(c.box);
    auto* v = new QVBoxLayout(c.box);
    v->setContentsMargins(0, 0, 0, 0);   // no frame of its own: the browser's .pair-invite is the field and its buttons
    v->setSpacing(CARD_GAP);
    auto* head = new QVBoxLayout;
    head->setSpacing(0);
    c.caption = new QLabel(c.box);
    c.caption->setObjectName(QStringLiteral("pairCardCaption"));
    c.caption->setTextFormat(Qt::PlainText);   // a failure's words can be a peer's
    c.caption->setWordWrap(true);
    head->addWidget(c.caption);
    c.answerRow = new QWidget(c.box);
    auto* answer = new QVBoxLayout(c.answerRow);
    answer->setContentsMargins(0, 0, 0, 0);
    c.answer = codeField(c.answerRow, QStringLiteral("pairAnswerIn"), tr("Paste the guest's answer code"));
    answer->addWidget(c.answer);
    head->addWidget(c.answerRow);
    v->addLayout(head);
    c.letIn = cardButton(tr("Let in"), "pairLetIn", "check", tr("Let this guest in"), c.box);
    QPushButton* paste = cardButton(tr("Paste"), "pairPasteAnswer", "paste", tr("Paste the guest's answer code from the clipboard"), c.box);
    paste->setAccessibleName(tr("Paste answer code"));
    c.again = cardButton(tr("Copy invite code"), "pairCopyInvite", "copy", tr("Copy this invite code again"), c.box);
    c.renew = cardButton(tr("New invite"), "pairRenewInvite", "refresh",
                         tr("Make a fresh invite for this guest and copy it"), c.box);
    c.cancel = cardButton(tr("Cancel"), "pairCancelInvite", "x", tr("Cancel this invite"), c.box);
    c.cancel->setAccessibleName(tr("Cancel invite"));
    c.cancel->setProperty("accentCta", false);
    makeModalDanger(c.cancel, QStringLiteral("x"));
    c.access = accessCombo(stencil::net::pair::newGuestAccess(), c.box, [this, guest = c.guest](const QString& a) {
      if (InviteCard* c = card(guest); c && h.setInviteAccess) h.setInviteAccess(c->id, a);
    });
    c.cancel->ensurePolished();   // as tall as the buttons beside it (user report: it sat shorter than Cancel)
    c.access->setFixedHeight(c.cancel->sizeHint().height());
    c.buttons = new QHBoxLayout;
    for (QPushButton* b : {c.letIn, paste, c.again, c.renew}) c.buttons->addWidget(b);
    c.buttons->addWidget(c.access);
    c.buttons->addWidget(c.cancel);
    c.buttons->addStretch(1);
    v->addLayout(c.buttons);
    const int guest = c.guest;
    connect(c.answer, &QLineEdit::textChanged, this, &PairDialog::refresh);
    // Return presses Let in itself, so the two are one gesture.
    connect(c.answer, &QLineEdit::returnPressed, c.letIn, [b = c.letIn] { if (b->isEnabled()) b->click(); });
    connect(c.letIn, &QPushButton::clicked, this, [this, guest] { letIn(guest); });
    connect(paste, &QPushButton::clicked, this, [this, guest] { if (InviteCard* c = card(guest)) pasteInto(c->answer); });
    connect(c.again, &QPushButton::clicked, this, [this, guest] {
      if (InviteCard* c = card(guest)) copyText(c->code, tr("Invite code"));
      tell(tr("Invite code copied again"));
    });
    connect(c.renew, &QPushButton::clicked, this, [this, guest, renew = c.renew] { support::spinIconOnce(renew); mintInvite(guest); });
    connect(c.cancel, &QPushButton::clicked, this, [this, guest] {
      if (InviteCard* c = card(guest); c && h.cancelInvite) h.cancelInvite(c->id);
      removeCard(guest);
      say(QString());
      refresh();
    });
    cardList->addWidget(c.slot);
    c.slot->hide();
    RowDust how = guestsMotion();
    how.quiet = cards.isEmpty();   // the first one arrives with its list
    cards << c;
    showDustRow(c.slot, true, how);
    renewCard(guest, id, code);
    syncGuests();
    sizeCards();
  }

  // The card waits for its guest's answer to invite `id`, its number unchanged.
  void PairDialog::renewCard(int guest, int id, const QString& code) {
    InviteCard* c = card(guest);
    if (!c) {
      if (h.cancelInvite) h.cancelInvite(id);
      return;
    }
    c->id = id;
    c->code = code;
    // A fresh invite is minted at Settings' default: the choice made on its card is put to it again (browser invites.js issue).
    if (h.setInviteAccess && c->access->property(ACCESS_CHOSEN_PROPERTY).toBool()) h.setInviteAccess(id, c->access->currentData().toString());
    c->answer->clear();
    setPhase(*c, Phase::WAITING);
    c->answer->setFocus();
  }

  // WAITING and CONNECTING take an answer; WITHDRAWN says why and offers a fresh invite instead.
  void PairDialog::setPhase(InviteCard& c, Phase phase, const QString& why) {
    c.phase = phase;
    const bool gone = phase == Phase::WITHDRAWN;
    c.caption->setText(why);   // only a spent or expired invite says anything (browser .pair-invite-note)
    c.caption->setVisible(gone);
    showDustRow(c.answerRow, !gone, guestsMotion());
    c.letIn->setVisible(!gone);
    if (auto* paste = c.box->findChild<QPushButton*>(QStringLiteral("pairPasteAnswer"))) paste->setVisible(!gone);
    c.again->setVisible(!gone);
    c.renew->setVisible(gone);
    sizeCards();
  }

  PairDialog::InviteCard* PairDialog::card(int guest) {
    for (InviteCard& c : cards)
      if (c.guest == guest) return &c;
    return nullptr;
  }

  void PairDialog::letIn(int guest) {
    InviteCard* c = card(guest);
    if (!c || !h.letIn) return;
    const int id = c->id;
    const int before = h.state ? int(h.state().peers.size()) : 0;
    c->phase = Phase::CONNECTING;
    gate(c->letIn, false, tr("This guest is connecting"));
    QPointer<PairDialog> self(this);
    say(tr("Connecting…"));
    h.letIn(id, c->answer->text().trimmed(), [self, guest, id, before](bool ok, QString result) {
      if (!self) return;
      InviteCard* c = self->card(guest);
      const bool spent = !ok && c && c->id == id && self->h.inviteOpen && !self->h.inviteOpen(id);
      if (ok) self->removeCard(guest);
      else if (spent) self->setPhase(*c, Phase::WITHDRAWN, tr("The guest couldn't connect — %1").arg(result));
      else if (c && c->id == id) c->phase = Phase::WAITING;   // the paste did not decode: a corrected one works
      if (!ok) {
        self->say(spent ? QString() : result, true);
      } else {
        self->say(tr("%1 is connecting").arg(result.isEmpty() ? tr("A guest") : result));
        self->connectingFrom = before;   // refresh() clears it once the guest is in
        // A hello that never lands ends on the host's own clock and says nothing: the line goes with it.
        QTimer::singleShot(self->connectingMs, self.data(), [self, words = self->note->text()] {
          if (self->connectingFrom >= 0 && self->note->text() == words) self->say(QString());
        });
      }
      self->refresh();
    });
  }

}  // namespace stencil::gui
