// MainWindow GUI e2e — the Pairing windows' own controls: an invite card's words dropped only when
// it is too narrow, Paste and the Viewer / Editor tip, and every wait on the other side cancellable (a
// join, a connecting invite). Fake hooks only; Projects to share is pairShares, the band pairBand, and
// how they look in each skin MainWindow.pairSkins.gui.cpp.
#include "../../MainWindow.gui.hpp"
#include "PairDialog.hpp"
#include "tipContent.hpp"
#include "../../../src/support/control/reveal/edgeFlight.hpp"

#include <QClipboard>
#include <QComboBox>
#include <QHoverEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QTabBar>
#include <QTabWidget>

using namespace stencil::gui;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static QList<PairDialog::ShareRow> rows(int n) {
    QList<PairDialog::ShareRow> out;
    for (int i = 0; i < n; ++i) out << PairDialog::ShareRow{QStringLiteral("p%1").arg(i), QStringLiteral("project %1").arg(i), i == 0};
    return out;
  }

  static PairDialog::State stateOf(const char* status, const char* role = "") {
    return PairDialog::State{QLatin1String(role), QLatin1String(status), {}, {}, {}, true, false};
  }

  template <typename T>
  static T* find(QWidget* w, const char* name) { return w->findChild<T*>(QLatin1String(name)); }

  static void showUp(QDialog& dlg) {
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));
    QTest::qWait(50);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  // The words show at the window's width and go only when the card is too narrow; tips and names stay.
  void cardButtonsDropTheirWordsOnlyWhenNarrow() {
    MainWindow win(nullptr, false);
    PairDialog::Hooks h;
    h.state = [] { return stateOf("hosting", "host"); };
    h.invite = [](PairDialog::Made done) { done(true, 1, QStringLiteral("STENCIL-OFFER-1:words")); };
    h.cancelInvite = [](int) {};
    h.inviteOpen = [](int) { return true; };
    PairDialog dlg(h, rows(1));
    showUp(dlg);
    find<QPushButton>(&dlg, "pairInvite")->click();
    QTRY_VERIFY(find<QPushButton>(&dlg, "pairCopyInvite"));
    auto* copy = find<QPushButton>(&dlg, "pairCopyInvite");
    auto* cancel = find<QPushButton>(&dlg, "pairCancelInvite");
    QTRY_COMPARE(copy->text(), QString("Copy invite code"));
    QCOMPARE(cancel->text(), QString("Cancel"));
    QCOMPARE(copy->toolTip(), QString("Copy this invite code again"));
    QCOMPARE(cancel->toolTip(), QString("Cancel this invite"));
    dlg.setMinimumWidth(1);
    dlg.resize(300, dlg.height());
    QTRY_VERIFY2(copy->text().isEmpty() && cancel->text().isEmpty(), "too narrow for the words: the glyphs alone");
    QVERIFY(!copy->icon().isNull() && !cancel->icon().isNull());
    QCOMPARE(copy->accessibleName(), QString("Copy invite code"));
    QCOMPARE(cancel->accessibleName(), QString("Cancel invite"));
    QCOMPARE(copy->toolTip(), QString("Copy this invite code again"));
    dlg.resize(MODAL_WIDTH, dlg.height());
    QTRY_COMPARE(copy->text(), QString("Copy invite code"));
    QCOMPARE(cancel->text(), QString("Cancel"));
  }

  // Paste fills a card's answer from the clipboard, trimmed, and says so when it is empty; the Join tab's rests
  // while hosting. The card's Viewer / Editor tip is the browser's, a heading over two bullets.
  void pasteAndTheAccessTip() {
    PairDialog::Hooks h;
    h.state = [] { return stateOf("hosting", "host"); };
    h.invite = [](PairDialog::Made done) { done(true, 1, QStringLiteral("STENCIL-OFFER-1:paste")); };
    h.cancelInvite = [](int) {};
    h.inviteOpen = [](int) { return true; };
    PairDialog dlg(h, rows(1));
    showUp(dlg);
    find<QPushButton>(&dlg, "pairInvite")->click();
    QTRY_VERIFY(find<QPushButton>(&dlg, "pairPasteAnswer"));
    QApplication::clipboard()->setText(QStringLiteral("  STENCIL-ANSWER-1:pasted \n"));
    find<QPushButton>(&dlg, "pairPasteAnswer")->click();
    QCOMPARE(find<QLineEdit>(&dlg, "pairAnswerIn")->text(), QString("STENCIL-ANSWER-1:pasted"));
    QVERIFY2(find<QPushButton>(&dlg, "pairLetIn")->isEnabled(), "a pasted answer offers Let in");
    QVERIFY2(!find<QPushButton>(&dlg, "pairPasteOffer")->isEnabled(), "a hosting window joins nothing: its Join tab's Paste rests");
    QApplication::clipboard()->clear();
    find<QPushButton>(&dlg, "pairPasteAnswer")->click();
    QVERIFY(find<QLabel>(&dlg, "pairNote")->text().contains("holds no text"));
    const Tip tip = parseTip(find<QComboBox>(&dlg, "pairAccess")->property(TIP_BASE_PROPERTY).toString());
    QCOMPARE(tip.title, QString("What this guest may do"));
    QCOMPARE(tip.blocks.size(), 2);
    QVERIFY(tip.blocks.at(0).kind == TipBlock::Kind::BULLET && tip.blocks.at(1).text.startsWith("Editor: "));
  }

  // A join waits on the host's answer: Cancel leaves, the page starts over, and a late answer is dropped.
  void aJoinWaitingForTheHostCancels() {
    int leaves = 0;
    PairDialog::Done joined;
    PairDialog::Hooks h;
    h.state = [] { return stateOf("idle"); };
    h.join = [&joined](const QString&, PairDialog::Done answered, PairDialog::Done j) {
      answered(true, QStringLiteral("STENCIL-ANSWER-1:wait"));
      joined = std::move(j);
    };
    h.leave = [&leaves] { ++leaves; };
    PairDialog dlg(h, {});
    showUp(dlg);
    find<QTabWidget>(&dlg, "pairTabs")->setCurrentIndex(1);
    find<QLineEdit>(&dlg, "pairOfferIn")->setText(QStringLiteral("STENCIL-OFFER-1:wait"));
    auto* join = find<QPushButton>(&dlg, "pairJoin");
    auto* cancel = find<QPushButton>(&dlg, "pairJoinCancel");
    QVERIFY(cancel->isHidden());
    join->click();
    QVERIFY2(cancel->isVisible() && !join->isEnabled(), "waiting: Cancel beside a resting Join");
    cancel->click();
    QCOMPARE(leaves, 1);
    QVERIFY2(cancel->isHidden() && join->isEnabled(), "cancelled: Join is back");
    QTRY_VERIFY2(find<QLineEdit>(&dlg, "pairAnswerOut")->parentWidget()->isHidden(), "the answer code goes");
    joined(false, QStringLiteral("linkLost"));
    QVERIFY2(find<QLabel>(&dlg, "pairNote")->isHidden(), "the cancelled join's late answer says nothing");
  }

  // Let in waits on the guest's link: the card's Cancel withdraws the invite mid-connect.
  void aConnectingInviteCancels() {
    QList<int> cancelled;
    PairDialog::Hooks h;
    h.state = [] { return stateOf("hosting", "host"); };
    h.invite = [](PairDialog::Made done) { done(true, 7, QStringLiteral("STENCIL-OFFER-1:slow")); };
    h.letIn = [](int, const QString&, PairDialog::Done) {};
    h.cancelInvite = [&cancelled](int id) { cancelled << id; };
    h.inviteOpen = [&cancelled](int id) { return !cancelled.contains(id); };
    PairDialog dlg(h, rows(1));
    showUp(dlg);
    find<QPushButton>(&dlg, "pairInvite")->click();
    QTRY_VERIFY(find<QLineEdit>(&dlg, "pairAnswerIn"));
    find<QLineEdit>(&dlg, "pairAnswerIn")->setText(QStringLiteral("STENCIL-ANSWER-1:slow"));
    find<QPushButton>(&dlg, "pairLetIn")->click();
    QVERIFY(!find<QPushButton>(&dlg, "pairLetIn")->isEnabled());
    auto* cancel = find<QPushButton>(&dlg, "pairCancelInvite");
    QVERIFY2(cancel->isVisible() && cancel->isEnabled(), "Cancel stays live while the guest connects");
    cancel->click();
    QCOMPARE(cancelled, QList<int>{7});
    QVERIFY2(find<QLabel>(&dlg, "pairNote")->isHidden(), "Connecting… goes with it");
    QTRY_VERIFY(dlg.findChildren<QFrame*>(QStringLiteral("pairInviteCard")).isEmpty());
  }

  // The window re-centres as it eases under a still pointer, and Qt sends no Leave: a tab it held hovered
  // kept its pill (user report). The ease's end un-hovers whatever the pointer is no longer over.
  void aTabLosesItsHoverWhenTheWindowEasesAway() {
    PairDialog::Hooks h;
    h.state = [] { return PairDialog::State{}; };
    PairDialog dlg(h, {});
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));
    auto* bar = dlg.findChild<QTabWidget*>(QStringLiteral("pairTabs"))->tabBar();
    const QPoint over = bar->tabRect(2).center();
    QHoverEvent enter(QEvent::HoverEnter, over, bar->mapToGlobal(over), QPoint());
    QApplication::sendEvent(bar, &enter);
    bar->setAttribute(Qt::WA_UnderMouse, true);
    QVERIFY2(bar->testAttribute(Qt::WA_SetCursor), "hovered, the tab wears the hand");
    if (bar->rect().contains(bar->mapFromGlobal(QCursor::pos()))) QSKIP("the pointer really is over the strip");
    stencil::support::dropStaleHovers(&dlg);
    QVERIFY2(!bar->underMouse() && !bar->testAttribute(Qt::WA_SetCursor), "the strip is un-hovered once the pointer is elsewhere");
  }


  // An arriving pour waits for rows still leaving its window (user report: the first card's picture landed
  // where its row stood before Start hosting folded, then jumped); with nothing leaving it runs at once.
  void anArrivingPourWaitsForLeavingRows() {
    QWidget page;
    bool ran = false;
    stencil::gui::whenSettled(&page, [&ran] { ran = true; });
    QVERIFY2(ran, "nothing leaving: at once");
    ran = false;
    stencil::gui::noteLeaving(&page, 150);
    stencil::gui::whenSettled(&page, [&ran] { ran = true; });
    QVERIFY2(!ran, "a row still leaving holds it back");
    QTRY_VERIFY2_WITH_TIMEOUT(ran, "…until it has gone", 1000);
  }
};

QTEST_MAIN(MainWindowGuiTest)
#include "MainWindow.pairWindow.gui.moc"
