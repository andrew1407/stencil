// Pairing with this machine's other windows (contracts/pair §8) over the real relay in a scratch folder: two
// real controllers through PairWindows and the Host page's section, the guest's question declined, withdrawn
// while it shows and accepted at the access picked meanwhile, a guest inviting no one, and each name gone on close.
#include "PairWindows.hpp"
#include "ServerClient.hpp"
#include "WindowRelay.hpp"
#include "pairFakes.hpp"

#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QPushButton>
#include <QTemporaryDir>
#include <optional>

#include "../../support/check.hpp"

using namespace stencil::gui;
using namespace pairfakes;
using stencil::net::pair::WindowRelay;

namespace {

  // Once the guest's question shows, `act` runs on it inside its own loop: accept, reject, or anything else.
  void onPrompt(int* asked, std::function<void(QDialog*)> act) {
    auto* t = new QTimer(qApp);
    QObject::connect(t, &QTimer::timeout, t, [t, asked, act] {
      auto* dlg = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dlg || dlg->objectName() != QLatin1String("stencilConfirmModal")) return;
      t->stop();
      ++*asked;
      act(dlg);
      t->deleteLater();
    });
    t->start(10);
  }

}  // namespace

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  QTemporaryDir scratch;
  const QString dir = scratch.path() + QStringLiteral("/pairWindows");
  installFakeSignaling();
  QObject owner;
  auto* hostMgr = new stencil::net::ConnectionManager(&owner);
  auto* annMgr = new stencil::net::ConnectionManager(&owner);
  PairController host(&owner, {[hostMgr] { return hostMgr; }, [] { return QStringLiteral("Host"); }, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}});
  PairController ann(&owner, {[annMgr] { return annMgr; }, [] { return QStringLiteral("Ann"); }, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}});
  QWidget hostWin, annWin;
  host.windows = new PairWindows(&host, new WindowRelay(dir), &hostWin, [] { return QStringLiteral("Plans"); });
  ann.windows = new PairWindows(&ann, new WindowRelay(dir), &annWin, [] { return QString(); });
  const QString annId = ann.windows->getRelay()->id();

  PairDialog::Hooks hk = hooksFor(&host);
  hk.windows = host.windows->sectionHooks();
  PairDialog dlg(hk, {});
  auto* section = dlg.findChild<PairWindowsSection*>();
  check(section && !section->isHidden(), "Other Stencil windows stands before the roll call answers: its answer moves no window");
  check(section && pumpUntil([&] { return section->rows() == 1; }), "the Host page lists the other window");
  auto* name = section->findChild<QLabel*>(QStringLiteral("pairWindowName"));
  check(name && name->text() == QLatin1String("Window with no project"), "…by its project, or as having none");

  int asked = 0;
  QStringList answers;
  onPrompt(&asked, [&answers](QDialog* d) {
    for (const QPushButton* b : d->findChildren<QPushButton*>()) answers << b->text().trimmed();
    d->reject();
  });
  section->findChild<QPushButton*>(QStringLiteral("pairWindowInvite"))->click();
  check(pumpUntil([&] { return asked == 1; }) && answers.contains(QLatin1String("Join")) && answers.contains(QLatin1String("Decline")),
        "the guest's question answers Join or Decline");
  auto* note = dlg.findChild<QLabel*>(QStringLiteral("pairNote"));
  check(pumpUntil([&] { return note->text().contains(QLatin1String("declined")); }) && asked == 1 && host.openInvites() == 0 &&
            ann.state().status == QLatin1String("idle"), "Decline: the host's invite is withdrawn, the guest stays alone");

  QStringList annNotices;
  QObject::connect(&ann, &PairController::notice, &owner, [&](const QString& t, const QString&) { annNotices << t; });
  // An unrelated question the guest's window already shows: a withdrawal closes only the invite's.
  QDialog unrelated(&annWin);
  unrelated.setObjectName(QStringLiteral("stencilConfirmModal"));
  unrelated.show();
  // The question's own loop runs inside the host's pump: the host's Cancel is pressed from in there.
  // …and so does one another flow opens over the invite's question while it shows.
  QDialog nested(&annWin);
  nested.setObjectName(QStringLiteral("stencilConfirmModal"));
  onPrompt(&asked, [&](QDialog*) {
    nested.show();
    section->findChild<QPushButton*>(QStringLiteral("pairWindowCancel"))->click();
  });
  section->findChild<QPushButton*>(QStringLiteral("pairWindowInvite"))->click();
  check(pumpUntil([&] { return asked == 2 && !annNotices.isEmpty(); }), "a second invite asks the guest again");
  check(!QApplication::activeModalWidget() && !annNotices.isEmpty() && annNotices.last().contains(QLatin1String("withdrew")) &&
            note->text() == QLatin1String("Invite withdrawn") && host.openInvites() == 0 && ann.state().status == QLatin1String("idle"),
        "Cancel withdraws it: the guest's question closes and says so, the host's place is free");
  check(unrelated.isVisible(), "…and a question the guest's window already had open stays open");
  check(nested.isVisible(), "…as does one opened over the invite's question after it");
  unrelated.hide();
  nested.hide();

  host.inviteTtlMs = 300;
  onPrompt(&asked, [](QDialog*) {});
  section->findChild<QPushButton*>(QStringLiteral("pairWindowInvite"))->click();
  check(pumpUntil([&] { return note->text().contains(QLatin1String("the invite closed")); }) && asked == 3 &&
            pumpUntil([] { return !QApplication::activeModalWidget(); }) && host.openInvites() == 0,
        "an invite that expires under a window invite takes it along: the guest's question closes");
  host.inviteTtlMs = 600000;

  {
    WindowRelay rawHost(dir);
    QString offerCode;
    auto* offer = pair::signaling().invite(QString(), {}, &owner);
    QObject::connect(offer, &pair::PairInvite::codeReady, &owner, [&](const QString& code) { offerCode = code; });
    pumpUntil([&] { return !offerCode.isEmpty(); });
    bool isAnswered = false;
    onPrompt(&asked, [](QDialog* d) { d->accept(); });
    rawHost.invite(annId, offerCode, QStringLiteral("Raw"), [&](const QString&, std::optional<WindowRelay::Failure> f) {
      isAnswered = !f;
      rawHost.withdraw(annId);
    }, 4000);
    check(pumpUntil([&] { return isAnswered && !ann.occupied(); }) && annNotices.last().contains(QLatin1String("withdrew")),
          "a host that withdraws after the guest answered ends the guest's join, which says so");
  }

  auto* access = section->findChild<QComboBox*>(QStringLiteral("pairAccess"));
  const auto pick = [access](const char* level) {
    access->setCurrentIndex(access->findData(QLatin1String(level)));
    emit access->activated(access->currentIndex());
  };
  pick("edit");
  onPrompt(&asked, [&](QDialog* d) {
    pick("view");
    d->accept();
  });
  section->findChild<QPushButton*>(QStringLiteral("pairWindowInvite"))->click();
  check(pumpUntil([&] { return ann.state().status == QLatin1String("joined"); }) && asked == 5 && ann.state().access == QLatin1String("view"),
        "Join pairs the two windows over the relay, at the access the row shows when the guest is let in");
  check(pumpUntil([&] { return section->rows() == 0 && !section->isHidden(); }), "a window let in answers no roll call: its row goes, and the section stays");
  check(ann.windows->getRelay()->busy(), "the joined window counts as busy");
  QString guestWhy;
  ann.windows->open(host.windows->getRelay()->id(), QStringLiteral("edit"), [&](bool, const QString& why, bool) { guestWhy = why; });
  check(guestWhy == QLatin1String("Only the host invites"), "a guest invites no one");

  ann.leave();
  host.leave();
  delete host.windows;
  delete ann.windows;
  check(!QFile::exists(dir + "/" + annId) && QDir(dir).entryList(QDir::Files).isEmpty(), "a closed window's relay leaves no name behind");
  return failures ? 1 : 0;
}
