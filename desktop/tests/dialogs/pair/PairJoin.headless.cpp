// The Join page once its join ends (browser ui/pair/joinTab.js), over the loopback seam of pairFakes.hpp:
// a join the host refuses says why in words and folds its spent answer, and Disconnect while the
// hello still waits is this side's own leave — the waiting join cancelled, no failure line.
#include "ServerClient.hpp"
#include "pairFakes.hpp"

#include <QApplication>
#include <QClipboard>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

#include "../../support/check.hpp"

using namespace stencil::gui;
using namespace pairfakes;

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  installFakeSignaling();
  QObject owner;
  auto* hostMgr = new stencil::net::ConnectionManager(&owner);
  auto* annMgr = new stencil::net::ConnectionManager(&owner);
  PairController host(&owner, {[hostMgr] { return hostMgr; }, [] { return QStringLiteral("Host"); }, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}});
  PairController ann(&owner, {[annMgr] { return annMgr; }, [] { return QStringLiteral("Ann"); }, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}});
  PairDialog hostDlg(hooksFor(&host), {{QStringLiteral("p1"), QStringLiteral("Shared"), true}});
  PairDialog annDlg(hooksFor(&ann), {});
  QObject::connect(&host, &PairController::changed, &hostDlg, &PairDialog::refresh);
  QObject::connect(&ann, &PairController::changed, &annDlg, &PairDialog::refresh);
  auto* newInvite = find<QPushButton>(&hostDlg, "pairInvite");
  auto* offerIn = find<QLineEdit>(&annDlg, "pairOfferIn");
  auto* answerOut = find<QLineEdit>(&annDlg, "pairAnswerOut");
  QWidget* answerBox = answerOut->parentWidget();
  auto* note = find<QLabel>(&annDlg, "pairNote");
  // The guest answers the invite on the clipboard; true once its answer code is out.
  const auto answer = [&] {
    offerIn->setText(QApplication::clipboard()->text());
    find<QPushButton>(&annDlg, "pairJoin")->click();
    return pumpUntil([&] { return !answerOut->text().isEmpty(); }) && !answerBox->isHidden();
  };

  newInvite->click();
  check(pumpUntil([&] { return cardsOf(&hostDlg).size() == 1; }), "New invite hosts and opens a card");
  const QString refused = QApplication::clipboard()->text();
  check(answer(), "Join shows the answer code to send back");
  pending[refused].secret = QStringLiteral("another-secret");   // the host's invite no longer matches what the guest holds
  QWidget* card = cardsOf(&hostDlg).first();
  card->findChild<QLineEdit*>(QStringLiteral("pairAnswerIn"))->setText(answerOut->text());
  card->findChild<QPushButton*>(QStringLiteral("pairLetIn"))->click();
  check(pumpUntil([&] { return ann.state().status == QLatin1String("ended"); }) && ann.state().endCode == QLatin1String("badSecret"),
        "the host refuses a guest whose secret does not match");
  check(note->property("failed").toBool() && note->text() == QStringLiteral("Couldn't join — the invite did not match"),
        "a refused join says why in words, never its close code");
  check(answerBox->isHidden() && answerOut->text().isEmpty(), "…and its spent answer folds away");
  check(find<QPushButton>(&annDlg, "pairJoinCancel")->isHidden() && find<QPushButton>(&annDlg, "pairDisconnect")->isHidden(),
        "…with nothing left to cancel or disconnect");

  check(pumpUntil([&] { return newInvite->isEnabled(); }), "the host can invite again");
  newInvite->click();
  check(pumpUntil([&] { return cardsOf(&hostDlg).size() == 1; }), "a second invite");
  const QString waiting = QApplication::clipboard()->text();
  check(waiting != refused && answer(), "the guest answers it");
  // The link opens with the host yet to let anyone in: the guest's hello waits, so it stands at Joining.
  emit answers.value(waiting)->linked(pending.value(waiting).guest);
  auto* disconnect = find<QPushButton>(&annDlg, "pairDisconnect");
  check(ann.state().status == QLatin1String("joining") && !disconnect->isHidden(), "a join whose hello waits stands at Joining, Disconnect on show");
  disconnect->click();
  check(ann.state().status == QLatin1String("ended") && note->isHidden(),
        "Disconnect while joining is this side's own leave: no failure line");
  check(answerBox->isHidden() && answerOut->text().isEmpty() && find<QPushButton>(&annDlg, "pairJoinCancel")->isHidden(),
        "…and the waiting join is cancelled with it: the answer folds, Cancel goes");
  check(find<QPushButton>(&annDlg, "pairJoin")->isEnabled(), "…the page ready to join again");

  host.leave();
  pumpUntil([&] { return hostMgr->getClients().isEmpty() && annMgr->getClients().isEmpty(); });
  std::printf("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
  return failures ? 1 : 0;
}
