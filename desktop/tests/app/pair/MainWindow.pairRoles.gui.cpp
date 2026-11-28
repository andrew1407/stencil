// MainWindow GUI e2e — the Pairing window by role: hosting greys Join (Advanced stays), a guest greys
// Host and Advanced, a greyed current tab falls back to the role's own; every resting control and tab
// says why in its tip's warning note; and a fold plays the motion mode in force, the window following it
// and never growing as it shuts, ending at the window's natural height. Fake hooks only.
#include "../../MainWindow.gui.hpp"
#include "FoldSection.hpp"
#include "PairDialog.hpp"
#include "tipContent.hpp"

#include <QCheckBox>
#include <QGraphicsOpacityEffect>
#include <QElapsedTimer>
#include <QListWidget>

using namespace stencil::gui;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  template <typename T>
  static T* find(QWidget* w, const char* name) { return w->findChild<T*>(QLatin1String(name)); }

  static void showUp(QDialog& dlg) {
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));
    QTest::qWait(50);
  }

  // The heading, then the reason on its own warning line, as composeControlTitle writes it.
  static bool says(const QString& tip, const QString& base, const QString& reason) {
    const QString plain = tip.trimmed().startsWith('<') ? tipPlainText(tip) : tip;
    return plain.startsWith(base) && plain.contains(reason) && !reason.contains(QStringLiteral(" — "));
  }

  static bool dusty(QWidget* w) {
    return !w->findChildren<QWidget*>(QString::fromLatin1(DisintegrateOverlay::OBJECT_NAME)).isEmpty() ||
           !w->findChildren<QGraphicsOpacityEffect*>().isEmpty();
  }

  static QList<PairDialog::ShareRow> rows(int n) {
    QList<PairDialog::ShareRow> out;
    for (int i = 0; i < n; ++i) out << PairDialog::ShareRow{QStringLiteral("p%1").arg(i), QStringLiteral("project %1").arg(i), i == 0};
    return out;
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void tabsFollowTheRole() {
    PairDialog::State s{{}, QStringLiteral("idle"), {}, {}, {}, true, false};
    PairDialog::Hooks h;
    h.state = [&s] { return s; };
    PairDialog dlg(h, rows(2));
    showUp(dlg);
    auto* tabs = find<QTabWidget>(&dlg, "pairTabs");
    for (int i = 0; i < 3; ++i) QVERIFY(tabs->isTabEnabled(i));
    tabs->setCurrentIndex(1);
    s = PairDialog::State{QStringLiteral("host"), QStringLiteral("hosting"), {}, {}, {}, true, false};
    dlg.refresh();
    QVERIFY2(tabs->isTabEnabled(0) && !tabs->isTabEnabled(1) && tabs->isTabEnabled(2), "hosting greys Join alone");
    QCOMPARE(tabs->currentIndex(), 0);
    QVERIFY(says(tabs->tabToolTip(1), QStringLiteral("Join a host with its invite code"),
                 QStringLiteral("This Stencil is hosting; disconnect first")));
    auto* bar = tabs->tabBar();
    QHoverEvent over(QEvent::HoverMove, bar->tabRect(1).center(), bar->mapToGlobal(bar->tabRect(1).center()), bar->tabRect(1).center());
    QCoreApplication::sendEvent(bar, &over);
    QVERIFY2(says(bar->toolTip(), QStringLiteral("Join a host with its invite code"), QStringLiteral("This Stencil is hosting; disconnect first")),
             "hovering the greyed tab raises the app's tip with its reason");
    tabs->setCurrentIndex(2);
    s = PairDialog::State{QStringLiteral("guest"), QStringLiteral("joined"), QStringLiteral("Host"), QStringLiteral("123456"), {}, true, false};
    dlg.refresh();
    QVERIFY2(!tabs->isTabEnabled(0) && tabs->isTabEnabled(1) && !tabs->isTabEnabled(2), "a guest greys Host and Advanced");
    QCOMPARE(tabs->currentIndex(), 1);
    QVERIFY(says(tabs->tabToolTip(0), QStringLiteral("Share projects and let guests in"),
                 QStringLiteral("This Stencil has joined a host; disconnect first")));
    s = PairDialog::State{QStringLiteral("guest"), QStringLiteral("ended"), {}, {}, {}, true, false};
    dlg.refresh();
    for (int i = 0; i < 3; ++i) QVERIFY2(tabs->isTabEnabled(i), "an ended pairing opens every tab again");
  }

  // Each resting control's tip is its heading over the reason, and the reason goes once it is live.
  void restingControlsSayWhy() {
    PairDialog::State s{QStringLiteral("host"), QStringLiteral("hosting"), {}, {}, {}, true, true};
    PairDialog::Hooks h;
    h.state = [&s] { return s; };
    h.invite = [](PairDialog::Made done) { done(true, 1, QStringLiteral("STENCIL-OFFER-1:why")); };
    h.cancelInvite = [](int) {};
    h.inviteOpen = [](int) { return true; };
    PairDialog dlg(h, {});
    showUp(dlg);
    auto* invite = find<QPushButton>(&dlg, "pairInvite");
    QVERIFY(!invite->isEnabled());
    QVERIFY(says(invite->toolTip(), QStringLiteral("Copies a new invite code"), QStringLiteral("No room for another guest; cancel an invite first")));
    QVERIFY(says(find<QPushButton>(&dlg, "pairShareAll")->toolTip(), QStringLiteral("Tick every project"), QStringLiteral("No saved projects to tick")));
    s.full = false;
    dlg.refresh();
    QCOMPARE(invite->toolTip(), QString("Copies a new invite code for one more guest"));
    invite->click();
    QTRY_VERIFY(find<QPushButton>(&dlg, "pairLetIn"));
    auto* letIn = find<QPushButton>(&dlg, "pairLetIn");
    QVERIFY(!letIn->isEnabled() && says(letIn->toolTip(), QStringLiteral("Let this guest in"), QStringLiteral("Paste the guest's answer first")));
    find<QLineEdit>(&dlg, "pairAnswerIn")->setText(QStringLiteral("STENCIL-ANSWER-1:why"));
    QVERIFY(letIn->isEnabled());
    QCOMPARE(letIn->toolTip(), QString("Let this guest in"));
    s = PairDialog::State{QStringLiteral("guest"), QStringLiteral("joined"), QStringLiteral("Host"), {}, {}, true, false};
    dlg.refresh();
    QVERIFY(says(find<QCheckBox>(&dlg, "pairFollow")->toolTip(), QStringLiteral("Every guest opens"), QStringLiteral("Only the host leads its guests")));
    QVERIFY(says(invite->toolTip(), QStringLiteral("Copies a new invite code"), QStringLiteral("Only the host invites guests")));
    s = PairDialog::State{{}, QStringLiteral("idle"), {}, {}, {}, true, false};
    dlg.refresh();
    auto* join = find<QPushButton>(&dlg, "pairJoin");
    QVERIFY(!join->isEnabled() && says(join->toolTip(), QStringLiteral("Answer the invite"), QStringLiteral("Paste an invite code first")));
    find<QLineEdit>(&dlg, "pairOfferIn")->setText(QStringLiteral("STENCIL-OFFER-1:why"));
    QVERIFY(join->isEnabled());
  }

  // The fold plays the motion mode in force, as a row does (rowDust): under Dust the list forms out of its
  // cloud, the window growing with it, and every frame the window stands as far along as the list; it ends
  // where a window built in that state stands, and with motion off it folds at once.
  void foldingPlaysTheMotionMode() {
    const auto motion = withMotion();
    PairDialog::Hooks h;
    h.state = [] { return PairDialog::State{{}, QStringLiteral("idle"), {}, {}, {}, true, false}; };
    PairDialog open(h, rows(5));
    showUp(open);
    QTest::mouseClick(find<QWidget>(&open, "pairShareHead"), Qt::LeftButton);
    QTRY_VERIFY(find<QListWidget>(&open, "pairShareList")->isVisible());
    QTest::qWait(1200);   // its own unfold landed: the height a window open on the list stands at
    PairDialog dlg(h, rows(7));
    showUp(dlg);
    const int folded = dlg.height();
    QTest::mouseClick(find<QWidget>(&dlg, "pairShareHead"), Qt::LeftButton);
    QTRY_VERIFY2(dusty(&dlg), "the list forms out of its cloud");
    QTRY_VERIFY2(dlg.height() > folded && dlg.height() < open.height(), "the window grows with the list, mid-slide");
    QTRY_COMPARE(dlg.height(), open.height());
    const auto cloudMs = [&dlg] {
      for (QWidget* c : dlg.findChildren<QWidget*>(QString::fromLatin1(DisintegrateOverlay::OBJECT_NAME)))
        if (auto* fx = dynamic_cast<DisintegrateOverlay*>(c)) return fx->durationMs();
      return -1;
    };
    // Opening forms twice as fast as a row; shutting keeps a row's clock (user report: the open lagged).
    QTRY_VERIFY(cloudMs() > 0);
    QCOMPARE(cloudMs(), stencil::support::motionMs(qRound(CANVAS_DUST_MS / FoldSection::OPEN_PACE)));
    QVERIFY(find<QListWidget>(&dlg, "pairShareList")->isVisible());
    // Shutting, the window never grows first: it only shrinks, to where it was.
    QTest::keyClick(find<QWidget>(&dlg, "pairShareHead"), Qt::Key_Space);
    int tallest = dlg.height();
    for (QElapsedTimer t; !t.isValid() || (t.elapsed() < 3000 && dlg.height() != folded);) {
      if (!t.isValid()) t.start();
      QTest::qWait(10);
      tallest = std::max(tallest, dlg.height());
    }
    QCOMPARE(tallest, open.height());
    QTRY_COMPARE(dlg.height(), folded);
    QTRY_VERIFY(!find<QListWidget>(&dlg, "pairShareList")->isVisible());
    const auto still = withoutMotion();
    QTest::mouseClick(find<QWidget>(&dlg, "pairShareHead"), Qt::LeftButton);
    QCOMPARE(dlg.height(), open.height());   // motion off: at once
  }
};

QTEST_MAIN(MainWindowGuiTest)
#include "MainWindow.pairRoles.gui.moc"
