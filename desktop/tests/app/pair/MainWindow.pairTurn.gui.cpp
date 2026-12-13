// MainWindow GUI e2e — the Pairing window's TURN relay on its Advanced tab (contracts/pair §8): an
// address refused when entered, the password masked and never shown back, the login held for the
// session and used by the next answer, Forget with its reason, and nothing of it on disk or in QSettings.
#include "../../MainWindowPair.gui.hpp"
#include "PairController.hpp"
#include "PairDialog.hpp"
#include "TurnLogin.hpp"
#include "tipContent.hpp"

#include <QTabWidget>

using namespace stencil::gui;
namespace pair = stencil::net::pair;

namespace {
  const QString URL = QStringLiteral("turn:relay.example.org:3478");
  const QString USER = QStringLiteral("ann-relay");
  const QString PASS = QStringLiteral("gui-turn-pass-0123");

  // An answer that only records what it gathered with.
  class SeenAnswer : public pair::PairAnswer {
   public:
    using pair::PairAnswer::PairAnswer;
    void cancel() override {}
  };
}  // namespace

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  // Typed as a user types, then Return: the field's commit.
  static void enter(QLineEdit* f, const QString& text) {
    f->setFocus();
    f->selectAll();
    QTest::keyClicks(f, text);
    QTest::keyClick(f, Qt::Key_Return);
  }

  // The Pairing window opened by the window itself, on Advanced; `act` runs inside its exec().
  static bool withAdvanced(MainWindow& win, const std::function<void(PairDialog*)>& act) {
    bool ran = false;
    QTimer::singleShot(300, &win, [&] {
      PairDialog* dlg = nullptr;
      for (int i = 0; i < 300 && !dlg; ++i)   // a window slow to open is waited for, never left open
        if (!(dlg = qobject_cast<PairDialog*>(QApplication::activeModalWidget()))) QTest::qWait(10);
      if (!dlg) return;
      find<QTabWidget>(dlg, "pairTabs")->setCurrentIndex(2);
      QTest::qWait(50);
      ran = true;
      act(dlg);
      dlg->reject();
    });
    win.parts.pair.openDialog();
    return ran;
  }

  static QString noteOf(PairDialog* dlg) {
    auto* note = find<QLabel>(dlg, "pairNote");
    return note->isVisible() ? note->text() : QString();
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }
  void init() { TurnLogin::instance().forget(); }

  void anAddressIsRefusedWhenEntered() {
    MainWindow win(nullptr, false);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QString said, kept;
    QVERIFY(withAdvanced(win, [&](PairDialog* dlg) {
      auto* turn = find<QLineEdit>(dlg, "pairTurn");
      enter(turn, QStringLiteral("turns:relay.example.org:5349"));
      said = noteOf(dlg);
      kept = turn->text();
    }));
    QCOMPARE(said, QString("Not a TURN address; write it as turn:host or turn:host:port"));
    QVERIFY2(kept.isEmpty(), "the refused address goes back to the held one (none)");
    QVERIFY(!TurnLogin::instance().login().isSet());
  }

  // Held once all three are in; the password field is masked, empties, and says it is held.
  void theLoginIsHeldMaskedAndUsed() {
    MainWindow win(nullptr, false);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    bool masked = false, forgetResting = false, forgetLive = false, emptied = false;
    QString restingTip, placeholder;
    QVERIFY(withAdvanced(win, [&](PairDialog* dlg) {
      auto* pass = find<QLineEdit>(dlg, "pairTurnPass");
      auto* forget = find<QPushButton>(dlg, "pairTurnForget");
      masked = pass->echoMode() == QLineEdit::Password;
      forgetResting = !forget->isEnabled();
      restingTip = tipPlainText(forget->toolTip());
      enter(find<QLineEdit>(dlg, "pairTurn"), URL);
      enter(find<QLineEdit>(dlg, "pairTurnUser"), USER);
      enter(pass, PASS);
      emptied = pass->text().isEmpty();
      placeholder = pass->placeholderText();
      forgetLive = forget->isEnabled();
    }));
    QVERIFY(masked);
    QVERIFY2(forgetResting && restingTip.contains("No relay login is held"), qPrintable(restingTip));
    const pair::TurnServer held = TurnLogin::instance().login();
    QVERIFY(held.url == URL && held.username == USER && held.password == PASS);
    QVERIFY2(emptied && placeholder == QLatin1String("Held for this session"), qPrintable(placeholder));
    QVERIFY(forgetLive);

    auto before = pair::signaling();
    pair::IceServers seen;
    pair::signaling().invite = [](const QString&, const pair::IceServers&, QObject*) -> pair::PairInvite* { return nullptr; };
    pair::signaling().answer = [&seen](const QString&, const QString&, const pair::IceServers& ice, QObject* p) -> pair::PairAnswer* {
      seen = ice;
      return new SeenAnswer(p);
    };
    win.pairing->joinCode(QStringLiteral("STENCIL-OFFER-1:any"), [](bool, QString) {}, [](bool, QString) {});
    win.pairing->leave();
    pair::signaling() = before;
    QVERIFY2(seen.turn.url == URL && seen.turn.username == USER && seen.turn.password == PASS,
             "an answer made while the login is held gathers with it");
    const QStringList leaks = placesHolding(PASS);
    QVERIFY2(leaks.isEmpty(), qPrintable(leaks.join(", ")));
    TurnLogin::instance().forget();
  }

  // Forget drops all three at once, and a login forgotten elsewhere empties the open window too.
  void forgetDropsTheLogin() {
    MainWindow win(nullptr, false);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    TurnLogin::instance().hold({URL, USER, PASS});
    QString shownUrl, shownUser, afterUrl, afterUser, elsewhereUrl;
    bool resting = false;
    QVERIFY(withAdvanced(win, [&](PairDialog* dlg) {
      shownUrl = find<QLineEdit>(dlg, "pairTurn")->text();
      shownUser = find<QLineEdit>(dlg, "pairTurnUser")->text();
      find<QPushButton>(dlg, "pairTurnForget")->click();
      afterUrl = find<QLineEdit>(dlg, "pairTurn")->text();
      afterUser = find<QLineEdit>(dlg, "pairTurnUser")->text();
      resting = !find<QPushButton>(dlg, "pairTurnForget")->isEnabled();
      TurnLogin::instance().hold({URL, USER, PASS});
      TurnLogin::instance().forget();
      elsewhereUrl = find<QLineEdit>(dlg, "pairTurn")->text();
    }));
    QVERIFY(shownUrl == URL && shownUser == USER);
    QVERIFY(afterUrl.isEmpty() && afterUser.isEmpty() && resting);
    QVERIFY(!TurnLogin::instance().login().isSet());
    QVERIFY2(elsewhereUrl.isEmpty(), "a login forgotten while the window is open leaves it too");
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.pairTurn.gui.moc"
