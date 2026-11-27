// An invite's life on its card (contracts/pair §8 Invites), over the loopback seam of pairFakes.hpp:
// a paste that does not decode leaves the invite open and a corrected one lets the guest in; an answer
// that decodes spends it, and a connection that then fails withdraws it, its card offering a new
// invite for the same guest, at the access picked on the card; an invite unanswered for its TTL is withdrawn
// the same way; a let-in guest whose hello never lands; and a closing window, which re-reads nothing.
#include "ServerClient.hpp"
#include "pairFakes.hpp"

#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

#include "../../support/check.hpp"

using namespace stencil::gui;
using namespace pairfakes;

namespace {

  QString captionOf(QWidget* card) { return card->findChild<QLabel*>(QStringLiteral("pairCardCaption"))->text(); }

  void letIn(QWidget* card, const QString& answer) {
    card->findChild<QLineEdit*>(QStringLiteral("pairAnswerIn"))->setText(answer);
    card->findChild<QPushButton*>(QStringLiteral("pairLetIn"))->click();
  }

  // A withdrawn card: its reason, a new invite for the same guest and Cancel, no live Let in.
  bool withdrawnCard(QWidget* card) {
    return shown(card, "pairRenewInvite") && shown(card, "pairCancelInvite") && !shown(card, "pairLetIn") &&
           !shown(card, "pairCopyInvite") && card->findChild<QLineEdit*>(QStringLiteral("pairAnswerIn"))->parentWidget()->isHidden();
  }

  // Back to waiting for an answer: the same card, a fresh code on the clipboard, one more open invite.
  bool renewed(PairController& host, QWidget* card, int guest, const QString& oldCode) {
    const int open = host.openInvites();
    QPushButton* renew = shown(card, "pairRenewInvite");
    if (!renew) return false;
    renew->click();
    return pumpUntil([&] { return shown(card, "pairLetIn") != nullptr; }) &&
           card->findChild<QLabel*>(QStringLiteral("pairCardCaption"))->isHidden() && guest > 0 && !shown(card, "pairRenewInvite") &&
           QApplication::clipboard()->text() != oldCode && host.openInvites() == open + 1;
  }

}  // namespace

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  installFakeSignaling();
  QObject owner;
  auto* hostMgr = new stencil::net::ConnectionManager(&owner);
  auto* annMgr = new stencil::net::ConnectionManager(&owner);
  PairController host(&owner, {[hostMgr] { return hostMgr; }, [] { return QStringLiteral("Host"); }, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}});
  PairController ann(&owner, {[annMgr] { return annMgr; }, [] { return QStringLiteral("Ann"); }, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}});
  PairDialog::Hooks hostHooks = hooksFor(&host);
  QList<QPair<int, QString>> accessSet;   // every invite's access as the window sets it: the invite's id, the level
  hostHooks.setInviteAccess = [&](int id, const QString& a) { accessSet << QPair<int, QString>(id, a); host.setInviteAccess(id, a); };
  PairDialog hostDlg(hostHooks, {{QStringLiteral("p1"), QStringLiteral("Shared"), true}});
  PairDialog annDlg(hooksFor(&ann), {});
  QObject::connect(&host, &PairController::changed, &hostDlg, &PairDialog::refresh);
  QObject::connect(&ann, &PairController::changed, &annDlg, &PairDialog::refresh);
  auto* newInvite = find<QPushButton>(&hostDlg, "pairInvite");
  auto* note = find<QLabel>(&hostDlg, "pairNote");

  newInvite->click();
  check(pumpUntil([&] { return cardsOf(&hostDlg).size() == 1; }), "New invite hosts and opens a card");
  QWidget* first = cardsOf(&hostDlg).first();
  find<QLineEdit>(&annDlg, "pairOfferIn")->setText(QApplication::clipboard()->text());
  find<QPushButton>(&annDlg, "pairJoin")->click();
  auto* answerOut = find<QLineEdit>(&annDlg, "pairAnswerOut");
  pumpUntil([answerOut] { return !answerOut->text().isEmpty(); });
  letIn(first, QStringLiteral("STENCIL-ANSWER-1:garbled"));
  check(note->property("failed").toBool() && note->text().contains(QLatin1String("invalid pairing code")) &&
            host.openInvites() == 1 && shown(first, "pairLetIn") && first->findChild<QPushButton*>(QStringLiteral("pairLetIn"))->isEnabled(),
        "a paste that does not decode leaves the invite open, Let in live");
  letIn(first, answerOut->text());
  check(pumpUntil([&ann] { return ann.state().status == QLatin1String("joined"); }) && cardsOf(&hostDlg).isEmpty(),
        "…and the corrected paste lets the guest in");

  newInvite->click();
  check(pumpUntil([&] { return cardsOf(&hostDlg).size() == 1; }), "a second guest's card");
  QWidget* second = cardsOf(&hostDlg).first();
  const QString spentCode = QApplication::clipboard()->text();
  letIn(second, spentCode + QStringLiteral("/ANSWER-DROP"));
  check(pumpUntil([&] { return withdrawnCard(second); }) &&
            captionOf(second) == QStringLiteral("The guest couldn't connect — the link dropped") && host.openInvites() == 0,
        "a connection that fails after its answer decoded spends the invite: the card says why, its place is free");
  check(renewed(host, second, 2, spentCode), "New invite revives the same card with a fresh code");
  // The hold an earlier animated leave left on the cards' row (rowDust.hpp) is not a quiet leave's.
  find<QWidget>(&hostDlg, "pairInviteScroll")->parentWidget()->setProperty(ROW_HOLD_MS_PROPERTY, 380);
  second->findChild<QPushButton*>(QStringLiteral("pairCancelInvite"))->click();
  check(host.openInvites() == 0 && cardsOf(&hostDlg).isEmpty(), "Cancel withdraws the renewed invite");
  check(!find<QLabel>(&hostDlg, "pairGuestsHint")->isHidden(), "the last card gone with its page not on show, the hint stands in again");

  host.inviteTtlMs = 150;
  newInvite->click();
  check(pumpUntil([&] { return cardsOf(&hostDlg).size() == 1; }) && host.openInvites() == 1, "a third guest's card");
  QWidget* third = cardsOf(&hostDlg).first();
  const QString picked = stencil::net::pair::newGuestAccess() == QLatin1String("view") ? QStringLiteral("edit") : QStringLiteral("view");
  auto* access = third->findChild<QComboBox*>(QStringLiteral("pairAccess"));
  access->setCurrentIndex(access->findData(picked));
  emit access->activated(access->currentIndex());   // a user's pick, away from Settings' default
  const int pickedFor = accessSet.isEmpty() ? 0 : accessSet.last().first;
  const QString expiringCode = QApplication::clipboard()->text();
  const int cancelsBefore = FakeInvite::cancels;
  check(pumpUntil([&] { return withdrawnCard(third); }, 2000) &&
            captionOf(third) == QStringLiteral("This invite expired"),
        "an invite unanswered for inviteTtlMs expires on its card");
  check(host.openInvites() == 0 && FakeInvite::cancels == cancelsBefore + 1 && !host.full(),
        "expiry cancels the offer and frees its place");
  host.inviteTtlMs = 600000;
  check(renewed(host, third, 3, expiringCode), "New invite renews the expired card");
  check(access->currentData().toString() == picked && accessSet.size() == 2 && accessSet.last().second == picked &&
            accessSet.last().first != pickedFor && host.inviteOpen(accessSet.last().first),
        "the renewed invite takes the access its card shows, not Settings' default (browser invites.js issue)");
  {
    const int open = host.openInvites();
    int made = 0, answers = 0;
    host.invite([&made](bool ok, int id, QString) { made = ok ? id : -1; });
    pumpUntil([&made] { return made != 0; });
    host.letIn(made, QStringLiteral("STENCIL-ANSWER-1:garbled"), [&answers](bool, QString) { ++answers; });
    emit host.findChildren<stencil::net::pair::PairInvite*>().last()->failed(QStringLiteral("the link dropped"));
    check(answers == 1 && host.openInvites() == open, "an offer dying after a garbled paste is withdrawn, the paste answered once");
  }
  host.leave();
  pumpUntil([&] { return hostMgr->getClients().isEmpty(); });
  check(host.openInvites() == 0 && cardsOf(&hostDlg).isEmpty(), "leaving drops every invite and card");

  // Let in, a guest whose hello never lands: nobody answered this invite, so its link stays silent.
  hostDlg.connectingMs = 60;
  newInvite->click();
  check(pumpUntil([&] { return cardsOf(&hostDlg).size() == 1; }), "an ended pairing hosts again for a new invite");
  letIn(cardsOf(&hostDlg).first(), QApplication::clipboard()->text() + QStringLiteral("/ANSWER"));
  check(!note->isHidden() && note->text() == QStringLiteral("Guest is connecting"), "a guest let in is said to be connecting");
  check(pumpUntil([&] { return note->isHidden(); }, 1500), "…and the line goes on its own clock when no hello lands");
  check(host.session() && host.session()->guestLinks() == 1 && host.openInvites() == 0,
        "the let-in link awaiting its hello is no open invite, but a link of the host's");
  {
    const int before = host.openInvites();
    QList<int> made;
    for (int i = 0; i < PairController::guestCap() && !host.full(); ++i)
      host.invite([&made](bool ok, int id, QString) { if (ok) made << id; });
    check(host.full() && host.openInvites() == PairController::guestCap() - 1 && before == 0,
          "it holds a place: open invites stop one short of maxGuests (§8)");
    pumpUntil([&] { return made.size() == host.openInvites(); });
    for (const int id : made) host.cancelInvite(id);
  }

  int reads = 0;
  const int openBefore = host.openInvites();
  {
    PairDialog::Hooks counted = hooksFor(&host);
    counted.state = [&] { ++reads; return pairWindowState(host); };
    PairDialog closing(counted, {});
    QObject::connect(&host, &PairController::changed, &closing, &PairDialog::refresh);
    find<QPushButton>(&closing, "pairInvite")->click();
    check(pumpUntil([&] { return cardsOf(&closing).size() == 1; }) && host.openInvites() == openBefore + 1, "a second window's invite");
    reads = 0;
  }
  check(host.openInvites() == openBefore && reads == 0, "a closing window withdraws its invite and re-reads nothing for it");
  std::printf("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
  return failures ? 1 : 0;
}
