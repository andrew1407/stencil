// PairInviteCards' cards: New invite mints an invite and copies its code, a card per guest holds their
// answer, Let in, the code again and Cancel, and a withdrawn invite's card offers a fresh one for the same
// guest (contracts/pair §8). Browser twin: ui/pair/invites.js.
#include "PairInviteCards.hpp"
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

  void PairInviteCards::mintInvite(int guest) {
    if (!hooks.invite) return;
    QPointer<PairInviteCards> self(this);
    minting = true;
    hooks.refresh();
    hooks.say(PairDialog::tr("Gathering this machine's addresses…"), false);
    // An invite still gathering when the window closed has no card to be answered on.
    hooks.invite([self, guest, cancel = hooks.cancelInvite](bool ok, int id, QString result) {
      if (!self) {
        if (ok && cancel) cancel(id);
        return;
      }
      self->minting = false;
      if (ok) {
        guest ? self->renewCard(guest, id, result) : self->addCard(id, result);
        self->hooks.copyText(result, PairDialog::tr("Invite code"));
      }
      if (ok) self->hooks.tell(PairDialog::tr("Invite code copied — send it to the guest, then paste their answer"));
      else self->hooks.say(result, true);
      self->hooks.refresh();
    });
  }

  void PairInviteCards::addCard(int id, const QString& code) {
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
    c.answer = PairDialog::codeField(c.answerRow, QStringLiteral("pairAnswerIn"), PairDialog::tr("Paste the guest's answer code"));
    answer->addWidget(c.answer);
    head->addWidget(c.answerRow);
    v->addLayout(head);
    c.letIn = cardButton(PairDialog::tr("Let in"), "pairLetIn", "check", PairDialog::tr("Let this guest in"), c.box);
    QPushButton* paste = cardButton(PairDialog::tr("Paste"), "pairPasteAnswer", "paste", PairDialog::tr("Paste the guest's answer code from the clipboard"), c.box);
    paste->setAccessibleName(PairDialog::tr("Paste answer code"));
    c.again = cardButton(PairDialog::tr("Copy invite code"), "pairCopyInvite", "copy", PairDialog::tr("Copy this invite code again"), c.box);
    c.renew = cardButton(PairDialog::tr("New invite"), "pairRenewInvite", "refresh",
                         PairDialog::tr("Make a fresh invite for this guest and copy it"), c.box);
    c.cancel = cardButton(PairDialog::tr("Cancel"), "pairCancelInvite", "x", PairDialog::tr("Cancel this invite"), c.box);
    c.cancel->setAccessibleName(PairDialog::tr("Cancel invite"));
    c.cancel->setProperty("accentCta", false);
    makeModalDanger(c.cancel, QStringLiteral("x"));
    c.access = PairDialog::accessCombo(stencil::net::pair::newGuestAccess(), c.box, [this, guest = c.guest](const QString& a) {
      if (InviteCard* c = card(guest); c && hooks.setInviteAccess) hooks.setInviteAccess(c->id, a);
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
    connect(c.answer, &QLineEdit::textChanged, this, [this] { hooks.refresh(); });
    // Return presses Let in itself, so the two are one gesture.
    connect(c.answer, &QLineEdit::returnPressed, c.letIn, [b = c.letIn] { if (b->isEnabled()) b->click(); });
    connect(c.letIn, &QPushButton::clicked, this, [this, guest] { letIn(guest); });
    connect(paste, &QPushButton::clicked, this, [this, guest] { if (InviteCard* c = card(guest)) hooks.pasteInto(c->answer); });
    connect(c.again, &QPushButton::clicked, this, [this, guest] {
      if (InviteCard* c = card(guest)) hooks.copyText(c->code, PairDialog::tr("Invite code"));
      hooks.tell(PairDialog::tr("Invite code copied again"));
    });
    connect(c.renew, &QPushButton::clicked, this, [this, guest, renew = c.renew] { support::spinIconOnce(renew); mintInvite(guest); });
    connect(c.cancel, &QPushButton::clicked, this, [this, guest] {
      if (InviteCard* c = card(guest); c && hooks.cancelInvite) hooks.cancelInvite(c->id);
      removeCard(guest);
      hooks.say(QString(), false);
      hooks.refresh();
    });
    cardList->addWidget(c.slot);
    c.slot->hide();
    RowDust how = hooks.motion();
    how.quiet = cards.isEmpty();   // the first one arrives with its list
    cards << c;
    showDustRow(c.slot, true, how);
    renewCard(guest, id, code);
    syncGuests();
    sizeCards();
  }

  // The card waits for its guest's answer to invite `id`, its number unchanged.
  void PairInviteCards::renewCard(int guest, int id, const QString& code) {
    InviteCard* c = card(guest);
    if (!c) {
      if (hooks.cancelInvite) hooks.cancelInvite(id);
      return;
    }
    c->id = id;
    c->code = code;
    // A fresh invite is minted at Settings' default: the choice made on its card is put to it again (browser invites.js issue).
    if (hooks.setInviteAccess && c->access->property(PairDialog::ACCESS_CHOSEN_PROPERTY).toBool()) hooks.setInviteAccess(id, c->access->currentData().toString());
    c->answer->clear();
    setPhase(*c, Phase::WAITING);
    c->answer->setFocus();
  }

  // WAITING and CONNECTING take an answer; WITHDRAWN says why and offers a fresh invite instead.
  void PairInviteCards::setPhase(InviteCard& c, Phase phase, const QString& why) {
    c.phase = phase;
    const bool gone = phase == Phase::WITHDRAWN;
    c.caption->setText(why);   // only a spent or expired invite says anything (browser .pair-invite-note)
    c.caption->setVisible(gone);
    showDustRow(c.answerRow, !gone, hooks.motion());
    c.letIn->setVisible(!gone);
    if (auto* paste = c.box->findChild<QPushButton*>(QStringLiteral("pairPasteAnswer"))) paste->setVisible(!gone);
    c.again->setVisible(!gone);
    c.renew->setVisible(gone);
    sizeCards();
  }

  PairInviteCards::InviteCard* PairInviteCards::card(int guest) {
    for (InviteCard& c : cards)
      if (c.guest == guest) return &c;
    return nullptr;
  }

  void PairInviteCards::gate(const PairDialog::State& s, bool hosting, bool guest, const QString& noRtc) {
    // One invite at a time: the next waits until this one's guest is in, or it is cancelled or spent.
    const bool open = minting || std::any_of(cards.begin(), cards.end(), [](const InviteCard& c) { return c.phase != Phase::WITHDRAWN; });
    const QString finish = PairDialog::tr("Finish the open invite first: let its guest in or cancel it");
    const QString noRoom = PairDialog::tr("No room for another guest; cancel an invite first");
    PairDialog::gate(inviteBtn, s.webrtc && !guest && !s.full && !open,
                     !s.webrtc ? noRtc : guest ? PairDialog::tr("Only the host invites guests") : open ? finish : noRoom);
    for (InviteCard& c : cards) {
      const bool waiting = c.phase == Phase::WAITING;
      const bool pasted = !c.answer->text().trimmed().isEmpty();
      PairDialog::gate(c.letIn, s.webrtc && hosting && waiting && pasted,
                       !s.webrtc ? noRtc : !waiting ? PairDialog::tr("This guest is connecting") : PairDialog::tr("Paste the guest's answer first"));
      PairDialog::gate(c.renew, s.webrtc && hosting && !s.full && !open, !s.webrtc ? noRtc : open ? finish : noRoom);
    }
  }

  void PairInviteCards::letIn(int guest) {
    InviteCard* c = card(guest);
    if (!c || !hooks.letIn) return;
    const int id = c->id;
    const int before = hooks.state ? int(hooks.state().peers.size()) : 0;
    c->phase = Phase::CONNECTING;
    PairDialog::gate(c->letIn, false, PairDialog::tr("This guest is connecting"));
    QPointer<PairInviteCards> self(this);
    hooks.say(PairDialog::tr("Connecting…"), false);
    hooks.letIn(id, c->answer->text().trimmed(), [self, guest, id, before](bool ok, QString result) {
      if (!self) return;
      InviteCard* c = self->card(guest);
      const bool spent = !ok && c && c->id == id && self->hooks.inviteOpen && !self->hooks.inviteOpen(id);
      if (ok) self->removeCard(guest);
      else if (spent) self->setPhase(*c, Phase::WITHDRAWN, PairDialog::tr("The guest couldn't connect — %1").arg(result));
      else if (c && c->id == id) c->phase = Phase::WAITING;   // the paste did not decode: a corrected one works
      if (!ok) {
        self->hooks.say(spent ? QString() : result, true);
      } else {
        self->hooks.say(PairDialog::tr("%1 is connecting").arg(result.isEmpty() ? PairDialog::tr("A guest") : result), false);
        self->hooks.connecting(before);
      }
      self->hooks.refresh();
    });
  }

}  // namespace stencil::gui
