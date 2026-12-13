// The Pairing window over three real PairControllers, its codes carried by the loopback seam of
// pairFakes.hpp (no radio): Start hosting, two invites open at once, two guests let in on their own
// cards (the "is connecting" note gone once each is in), each guest's row with its own verification
// code on the host and that code alone on the guest, a joined guest's spent codes gone from its Join page,
// the tabs each role rules out greyed, a second pairing refused, Guests follow my editor, the cap refusing
// one invite more, a closed window withdrawing its invites, Remove ending one guest alone, and Disconnect.
#include "ServerClient.hpp"
#include "pairFakes.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QClipboard>
#include <QLabel>
#include <QKeyEvent>
#include <QLineEdit>
#include <QPushButton>
#include <QTabWidget>

#include "../../support/check.hpp"

using namespace stencil::gui;
using namespace pairfakes;

namespace {

  // Return in a field, as the keyboard sends it: it reaches the dialog too, whose default button must not fire.
  void pressReturn(QLineEdit* field) {
    QKeyEvent down(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier), up(QEvent::KeyRelease, Qt::Key_Return, Qt::NoModifier);
    QApplication::sendEvent(field, &down);
    QApplication::sendEvent(field, &up);
  }

  // `guest` answers the invite `code` from its own window, and the host lets it in on `card`: by the
  // buttons, or by Return in each field (`enter`), which does what the button beside it does.
  bool joinOn(PairDialog& guestDlg, PairController& guest, QWidget* card, const QString& code, bool enter = false) {
    auto* offerIn = find<QLineEdit>(&guestDlg, "pairOfferIn");
    offerIn->setText(code);
    if (enter) pressReturn(offerIn);
    else find<QPushButton>(&guestDlg, "pairJoin")->click();
    auto* answerOut = find<QLineEdit>(&guestDlg, "pairAnswerOut");
    if (!pumpUntil([answerOut] { return !answerOut->text().isEmpty(); })) return false;
    if (answerOut->parentWidget()->isHidden()) return false;   // Join shows the answer code to send back
    auto* answerIn = card->findChild<QLineEdit*>(QStringLiteral("pairAnswerIn"));
    answerIn->setText(answerOut->text());
    if (enter) pressReturn(answerIn);
    else card->findChild<QPushButton*>(QStringLiteral("pairLetIn"))->click();
    return pumpUntil([&guest] { return guest.state().status == QLatin1String("joined"); });
  }

}  // namespace

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  installFakeSignaling();
  PairFollow::writeOn(true);
  QObject owner;
  auto* hostMgr = new stencil::net::ConnectionManager(&owner);
  auto* annMgr = new stencil::net::ConnectionManager(&owner);
  auto* bobMgr = new stencil::net::ConnectionManager(&owner);
  PairController host(&owner, {[hostMgr] { return hostMgr; }, [] { return QStringLiteral("Host"); }, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}});
  PairController ann(&owner, {[annMgr] { return annMgr; }, [] { return QStringLiteral("Ann"); }, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}});
  PairController bob(&owner, {[bobMgr] { return bobMgr; }, [] { return QStringLiteral("Bob"); }, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}});
  PairDialog hostDlg(hooksFor(&host), {{QStringLiteral("p1"), QStringLiteral("Shared"), true}});
  PairDialog annDlg(hooksFor(&ann), {});
  PairDialog bobDlg(hooksFor(&bob), {});
  QObject::connect(&host, &PairController::changed, &hostDlg, &PairDialog::refresh);
  QObject::connect(&ann, &PairController::changed, &annDlg, &PairDialog::refresh);
  QObject::connect(&bob, &PairController::changed, &bobDlg, &PairDialog::refresh);

  check(find<QWidget>(&hostDlg, "pairBand")->isHidden(), "an idle window shows no status row (browser peers.js)");
  check(find<QPushButton>(&hostDlg, "pairDisconnect")->isHidden(), "Disconnect waits for a pairing: hidden until then");
  find<QPushButton>(&hostDlg, "pairHost")->click();
  check(pumpUntil([&host] { return host.state().status == QLatin1String("hosting"); }), "Start hosting hosts");
  check(find<QLabel>(&hostDlg, "pairStatus")->text().startsWith(QLatin1String("Hosting")), "the band says hosting");
  check(find<QPushButton>(&hostDlg, "pairHost")->parentWidget()->isHidden(),
        "Start hosting folds away while hosting (browser hostTab.js #pair-host-actions)");
  check(cardsOf(&hostDlg).isEmpty() && !find<QLabel>(&hostDlg, "pairGuestsHint")->isHidden(),
        "no invite yet: no empty code box, only the hint");
  auto* newInvite = find<QPushButton>(&hostDlg, "pairInvite");
  newInvite->click();
  check(pumpUntil([&hostDlg] { return cardsOf(&hostDlg).size() == 1; }), "New invite opens a card");
  const QString firstCode = QApplication::clipboard()->text();
  check(!newInvite->isEnabled() && newInvite->toolTip().contains(QLatin1String("Finish the open invite first")),
        "one invite at a time: New invite rests, saying why, until this one is done");
  QWidget* first = cardsOf(&hostDlg).at(0);
  check(find<QWidget>(&annDlg, "pairAnswerOut")->parentWidget()->isHidden(), "the answer code waits for a join");
  check(!first->findChild<QPushButton*>(QStringLiteral("pairLetIn"))->isEnabled(), "Let in waits for this guest's answer");
  check(first->findChild<QComboBox*>(QStringLiteral("pairAccess"))->currentData() == QLatin1String("view"), "a fresh invite starts at Viewer");
  stencil::net::pair::setNewGuestAccess(QStringLiteral("edit"));
  hostDlg.refresh();
  check(first->findChild<QComboBox*>(QStringLiteral("pairAccess"))->currentData() == QLatin1String("edit"), "a card left alone follows Settings' new default");
  stencil::net::pair::setNewGuestAccess(QString());
  hostDlg.refresh();
  QApplication::clipboard()->setText(QStringLiteral(" FAKE-\nPASTED \n"));
  find<QPushButton>(&bobDlg, "pairPasteOffer")->click();
  check(find<QLineEdit>(&bobDlg, "pairOfferIn")->text() == QLatin1String("FAKE-PASTED"),
        "an idle Join tab's Paste fills the code, the whitespace a wrapped copy carries gone");
  const int codeCap = stencil::net::pair::config().code.value(QLatin1String("maxCodeChars")).toInt();
  QApplication::clipboard()->setText(QString(codeCap + 1, QLatin1Char('A')));
  find<QPushButton>(&bobDlg, "pairPasteOffer")->click();
  check(codeCap > 0 && find<QLineEdit>(&bobDlg, "pairOfferIn")->text().size() == codeCap + 1,
        "a code over the cap reaches the decoder whole, to be refused as too long: the field never cuts it to fit");
  find<QLineEdit>(&bobDlg, "pairOfferIn")->clear();
  QApplication::clipboard()->setText(firstCode);
  check(joinOn(annDlg, ann, first, firstCode), "Let in on the card brings its guest in");
  check(find<QLineEdit>(&annDlg, "pairAnswerOut")->parentWidget()->isHidden() && find<QLineEdit>(&annDlg, "pairAnswerOut")->text().isEmpty() &&
            find<QLineEdit>(&annDlg, "pairOfferIn")->text().isEmpty(),
        "once joined, the spent answer folds away and both codes go (browser joinTab.js)");
  check(pumpUntil([&] { return cardsOf(&hostDlg).isEmpty() && host.openInvites() == 0; }), "the card let in goes");
  auto* hostNote = find<QLabel>(&hostDlg, "pairNote");
  check(pumpUntil([&] { return host.state().peers.size() == 1 && hostNote->isHidden(); }),
        "the host's \"is connecting\" note clears once the guest is welcomed");
  check(pumpUntil([&] { return newInvite->isEnabled(); }), "…and New invite is offered again");
  newInvite->click();
  check(pumpUntil([&hostDlg] { return cardsOf(&hostDlg).size() == 1; }), "a second invite once the first is done");
  const QString secondCode = QApplication::clipboard()->text();
  check(secondCode != firstCode && firstCode.startsWith(QLatin1String("FAKE-OFFER")), "each invite copies its own code");
  int closed = 0;   // the windows are never shown, so a button that closes one shows only as `finished`
  for (QDialog* d : {static_cast<QDialog*>(&hostDlg), static_cast<QDialog*>(&bobDlg)})
    QObject::connect(d, &QDialog::finished, d, [&closed] { ++closed; });
  check(joinOn(bobDlg, bob, cardsOf(&hostDlg).at(0), secondCode, true), "Return joins and lets the second guest in, as the buttons do");
  check(closed == 0 && host.state().status == QLatin1String("hosting"), "…and fires no other button of either window");
  check(pumpUntil([&] { return hostNote->isHidden(); }), "the second guest's note clears too");

  const QString annCode = pending.value(firstCode).verification, bobCode = pending.value(secondCode).verification;
  check(pumpUntil([&] { return peerRowsOf(&hostDlg) == QStringList{"Ann · " + annCode, "Bob · " + bobCode}; }) &&
            annCode != bobCode,
        "the host has a row per guest, each beside that guest's own code");
  check(find<QLabel>(&hostDlg, "pairStatus")->text() == QStringLiteral("Hosting"), "with guests in, the band says it hosts; the list below counts them");
  check(peerRowsOf(&annDlg).isEmpty() && !find<QPushButton>(&annDlg, "pairRemoveGuest"),
        "a guest's band has no guest rows and no Remove: its Disconnect is enough");
  check(find<QLabel>(&hostDlg, "pairVerify")->isHidden(), "the host's band shows no single code");
  check(find<QLabel>(&annDlg, "pairVerify")->text() == annCode && find<QLabel>(&bobDlg, "pairVerify")->text() == bobCode,
        "each guest's band shows its own code");
  check(find<QLabel>(&annDlg, "pairStatus")->text() == QLatin1String("Joined Host"), "the guest's band names the host");
  check(annMgr->getClients().size() == 1 && annMgr->snapshot().isEmpty(), "the guest's connection is live, never saved");
  auto* hostTabs = find<QTabWidget>(&hostDlg, "pairTabs");
  auto* annTabs = find<QTabWidget>(&annDlg, "pairTabs");
  check(hostTabs->isTabEnabled(0) && !hostTabs->isTabEnabled(1) && hostTabs->isTabEnabled(2),
        "hosting greys Join; Advanced stays for the STUN address a new invite reads");
  check(!annTabs->isTabEnabled(0) && annTabs->isTabEnabled(1) && !annTabs->isTabEnabled(2) && annTabs->currentIndex() == 1,
        "a guest greys Host and Advanced, and stands on Join");
  QStringList again;
  host.host({}, [&again](bool ok, QString why) { if (!ok) again << why; });
  ann.joinCode(QStringLiteral("FAKE-OFFER:9"), [&again](bool ok, QString why) { if (!ok) again << why; }, {});
  check(again.size() == 2 && again.at(0) == QStringLiteral("already pairing — leave first") &&
            again.at(1) == again.at(0),
        "a second host or join is refused while pairing");
  auto* follow = find<QCheckBox>(&hostDlg, "pairFollow");
  check(follow && follow->isChecked() && follow->isEnabled() && follow->text() == QLatin1String("Guests follow my editor"),
        "the host's Guests follow my editor is ticked by default");
  check(!find<QCheckBox>(&annDlg, "pairFollow")->isEnabled(), "a guest cannot change the host's following");
  follow->click();
  check(!host.state().follow && !PairFollow::readOn(), "unticking turns the host's following off");
  follow->click();
  check(host.state().follow && follow->isChecked(), "ticking it again turns it back on");

  newInvite->click();
  pumpUntil([&hostDlg] { return cardsOf(&hostDlg).size() == 1; });
  QStringList refusals;
  for (int i = 0; i <= PairController::guestCap() && refusals.isEmpty(); ++i)
    host.invite([&refusals](bool ok, int, QString why) { if (!ok) refusals << why; });
  pumpUntil([&] { return !refusals.isEmpty(); });
  check(host.full() && host.openInvites() == PairController::guestCap() - 2 && refusals.size() == 1 &&
            refusals.first().contains(QString::number(PairController::guestCap())),
        "invites and guests together stop at caps.maxGuests, refused with the cap named");
  hostDlg.refresh();
  check(!newInvite->isEnabled(), "New invite greys at the cap");
  cardsOf(&hostDlg).first()->findChild<QPushButton*>(QStringLiteral("pairCancelInvite"))->click();
  check(!host.full() && cardsOf(&hostDlg).isEmpty() && newInvite->isEnabled(),
        "Cancel withdraws that invite and makes room again");
  const int openBefore = host.openInvites();
  {
    PairDialog extra(hooksFor(&host), {});
    find<QPushButton>(&extra, "pairInvite")->click();
    pumpUntil([&extra] { return cardsOf(&extra).size() == 1; });
  }
  {
    PairDialog gathering(hooksFor(&host), {});
    find<QPushButton>(&gathering, "pairInvite")->click();   // closed before its addresses are in
  }
  pumpUntil([&] { return host.openInvites() == openBefore; });
  check(host.openInvites() == openBefore, "closing a Pairing window withdraws its invites, carded or still gathering");

  QPushButton* removeAnn = nullptr;
  for (QWidget* r : hostDlg.findChildren<QWidget*>(QStringLiteral("pairPeerRow")))
    if (r->findChild<QLabel*>(QStringLiteral("pairPeerName"))->property(PairDialog::FULL_TEXT_PROPERTY) == QLatin1String("Ann"))
      removeAnn = r->findChild<QPushButton*>(QStringLiteral("pairRemoveGuest"));
  check(removeAnn && removeAnn->toolTip() == QStringLiteral("Disconnect this guest"), "each guest's row has its Remove");
  if (removeAnn) removeAnn->click();
  check(pumpUntil([&] { return ann.state().status == QLatin1String("ended"); }) && ann.state().endCode == QLatin1String("removed"),
        "Remove ends that guest's link with removed");
  check(find<QLabel>(&annDlg, "pairStatus")->text() == QStringLiteral("The pairing has ended — the host removed you"),
        "the removed guest's band says the host removed it");
  check(pumpUntil([&] { return peerRowsOf(&hostDlg) == QStringList{"Bob · " + bobCode}; }) &&
            bob.state().status == QLatin1String("joined") && host.state().status == QLatin1String("hosting"),
        "the other guest and the pairing stay");
  check(find<QLabel>(&hostDlg, "pairStatus")->text() == QStringLiteral("Hosting"), "one guest left in: still just Hosting");

  find<QPushButton>(&hostDlg, "pairDisconnect")->click();
  check(pumpUntil([&] { return ann.state().status == QLatin1String("ended") && bob.state().status == QLatin1String("ended"); }),
        "Disconnect ends every side");
  const auto drained = [&] { return hostMgr->getClients().isEmpty() && annMgr->getClients().isEmpty() && bobMgr->getClients().isEmpty(); };
  pumpUntil(drained);
  check(drained(), "every connection leaves its manager");
  check(find<QPushButton>(&hostDlg, "pairHost")->isEnabled() &&
            !find<QPushButton>(&hostDlg, "pairHost")->parentWidget()->isHidden(),
        "an ended pairing can host again");
  check(host.openInvites() == 0 && cardsOf(&hostDlg).isEmpty(), "an ended pairing drops every invite and card");

  // A peer's name is shown as text, never read as markup.
  const QString evil = QStringLiteral("<b>x</b><a href=\"https://evil.example\">go</a>");
  PairDialog::Hooks named;
  named.state = [evil] { return PairDialog::State{"guest", "joined", evil, "", {{evil, QString()}}, true}; };
  PairDialog marked(named, {});
  auto* status = find<QLabel>(&marked, "pairStatus");
  PairDialog::Hooks hosting;
  hosting.state = [evil] { return PairDialog::State{"host", "hosting", {}, {}, {{evil, "123456", 1}}, true}; };
  PairDialog markedHost(hosting, {});
  auto* rowName = find<QLabel>(&markedHost, "pairPeerName");
  check(status->textFormat() == Qt::PlainText && status->text().contains(evil) && rowName &&
            rowName->textFormat() == Qt::PlainText && rowName->property(PairDialog::FULL_TEXT_PROPERTY) == evil &&
            find<QLabel>(&marked, "pairNote")->textFormat() == Qt::PlainText,
        "the Pairing band shows a peer's name as plain text");
  std::printf("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
  return failures ? 1 : 0;
}
