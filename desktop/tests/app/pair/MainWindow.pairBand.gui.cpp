// MainWindow GUI e2e — the Pairing window's band and its connected guests: one band row, Disconnect's
// cross centred on the status words; the Host tab's Connected guests, a row per guest (name, its own
// code, a trash that removes that guest alone) rebuilt only when the guests change, folding with its
// count; a guest's single code in the band with no Remove; and the "is connecting" note cleared once the
// guest is in or the pairing ends. Fake hooks only.
#include "../../MainWindow.gui.hpp"
#include "PairDialog.hpp"

using namespace stencil::gui;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static constexpr const char* CODE_TIP = "Verification code — the other side's Pairing window shows these same six "
                                          "digits. If they differ, someone is between you: disconnect.";

  template <typename T>
  static T* find(QWidget* w, const char* name) { return w->findChild<T*>(QLatin1String(name)); }

  static QList<QWidget*> rowsOf(QWidget* dlg) {
    QList<QWidget*> rows;
    for (QWidget* r : dlg->findChildren<QWidget*>(QStringLiteral("pairPeerRow")))
      if (!r->isHidden()) rows << r;
    return rows;
  }

  static void showUp(QDialog& dlg) {
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));
    QTest::qWait(50);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  // The words left, Disconnect right, both centred on the one row; its glyph is a cross, host or guest (user report).
  void theBandIsOneCentredRow() {
    PairDialog::State s{QStringLiteral("guest"), QStringLiteral("joined"), QStringLiteral("Host"), QStringLiteral("424242"), {}, true};
    PairDialog::Hooks h;
    h.state = [&s] { return s; };
    PairDialog dlg(h, {});
    showUp(dlg);
    auto* status = find<QLabel>(&dlg, "pairStatus");
    auto* leave = find<QPushButton>(&dlg, "pairDisconnect");
    auto* code = find<QLabel>(&dlg, "pairVerify");
    QVERIFY(leave->isVisible() && code->isVisible());
    QWidget* band = find<QWidget>(&dlg, "pairBand");
    const auto midY = [band](QWidget* w) { return w->mapTo(band, w->rect().center()).y(); };
    QVERIFY2(std::abs(midY(leave) - midY(status)) <= 1, "Disconnect sits centred on the status row");
    QVERIFY2(std::abs(midY(code) - midY(status)) <= 1, "the guest's code too");
    QVERIFY(leave->mapTo(band, QPoint()).x() > code->mapTo(band, QPoint()).x() &&
            code->mapTo(band, QPoint()).x() > status->mapTo(band, QPoint()).x());
    QCOMPARE(leave->icon().pixmap(QSize(15, 15)).toImage(),
             labelIcon(QStringLiteral("x"), QColor("#ffffff"), 15).pixmap(QSize(15, 15)).toImage());
    QVERIFY(leave->property("dangerCta").toBool());
    const int tall = band->height();
    s = PairDialog::State{QStringLiteral("guest"), QStringLiteral("ended"), {}, {}, {}, true};
    dlg.refresh();
    QVERIFY(leave->isHidden());
    QCOMPARE(band->height(), tall);   // its room stays: the band never jumps
  }

  // Each guest its own row in the Host tab; an unchanged refresh keeps the rows; Remove names its guest;
  // one leaving goes alone; the section folds with its count and goes with the last guest.
  void aHostListsEachGuestWithItsCodeAndRemove() {
    PairDialog::State s{QStringLiteral("host"), QStringLiteral("hosting"), {}, {}, {}, true, false};
    QList<int> removed;
    PairDialog::Hooks h;
    h.state = [&s] { return s; };
    h.removeGuest = [&removed](int id) { removed << id; };
    PairDialog dlg(h, {});
    showUp(dlg);
    auto* status = find<QLabel>(&dlg, "pairStatus");
    QCOMPARE(status->text(), QString("Hosting — waiting for a guest"));
    QVERIFY(rowsOf(&dlg).isEmpty());
    s.peers = {{QStringLiteral("Ann"), QStringLiteral("111111"), 3}, {QStringLiteral("Bob"), QStringLiteral("222222"), 4}};
    dlg.refresh();
    QTRY_COMPARE(rowsOf(&dlg).size(), 2);
    QCOMPARE(status->text(), QString("Hosting"));
    const QList<QWidget*> rows = rowsOf(&dlg);
    QWidget* hostTab = find<QTabWidget>(&dlg, "pairTabs")->widget(0);
    QVERIFY2(hostTab->isAncestorOf(rows[0]) && !find<QWidget>(&dlg, "pairBand")->isAncestorOf(rows[0]), "the rows are the Host tab's");
    auto* head = find<QWidget>(&dlg, "pairGuestHead");
    QCOMPARE(find<QLabel>(&dlg, "pairGuestCount")->text(), QString("2"));
    QVERIFY2(head->mapTo(hostTab, QPoint()).y() > find<QWidget>(&dlg, "pairFollow")->mapTo(hostTab, QPoint()).y() &&
                 head->mapTo(hostTab, QPoint()).y() < find<QWidget>(&dlg, "pairShareHead")->mapTo(hostTab, QPoint()).y(),
             "under Guests follow my editor, above Projects to share");
    QCOMPARE(rows[0]->findChild<QLabel*>("pairPeerName")->text(), QString("Ann"));
    auto* code = rows[1]->findChild<QLabel*>("pairPeerCode");
    QCOMPARE(code->text(), QString("222222"));
    QCOMPARE(code->toolTip(), QString::fromUtf8(CODE_TIP));
    QCOMPARE(code->accessibleName(), QString("Verification code 222222"));
    dlg.refresh();
    QCOMPARE(rowsOf(&dlg), rows);   // nothing changed: the same rows, not rebuilt
    auto* remove = rows[0]->findChild<QPushButton*>("pairRemoveGuest");
    QVERIFY2(remove->text().isEmpty() && !remove->icon().isNull() && remove->property("dangerCta").toBool(),
             "an icon-only red trash");
    QCOMPARE(remove->toolTip(), QString("Disconnect this guest"));
    QCOMPARE(remove->accessibleName(), QString("Remove Ann"));
    QVERIFY2(!rows[0]->isVisible() && !head->property("expanded").toBool(), "every opening starts with the guests folded");
    QTest::mouseClick(head, Qt::LeftButton);
    QTRY_VERIFY2(rows[0]->isVisible() && head->property("expanded").toBool(), "the header opens them");
    QTest::keyClick(head, Qt::Key_Space);
    QTRY_VERIFY(!rows[0]->isVisible());
    QTest::keyClick(head, Qt::Key_Space);
    QTRY_VERIFY(rows[0]->isVisible());
    remove->click();
    QCOMPARE(removed, QList<int>{3});
    s.peers.removeFirst();
    dlg.refresh();
    QTRY_COMPARE(rowsOf(&dlg).size(), 1);
    QCOMPARE(rowsOf(&dlg).first(), rows[1]);
    QCOMPARE(status->text(), QString("Hosting"));
    s.status = QStringLiteral("ended");
    s.peers.clear();
    dlg.refresh();
    QTRY_VERIFY(rowsOf(&dlg).isEmpty());
    QTRY_VERIFY2(head->parentWidget()->isHidden(), "no guest: no section");
  }

  // Past four guests the list scrolls: six open no taller than four.
  void manyGuestsScroll() {
    const auto peers = [](int n) {
      QList<PairDialog::Peer> out;
      for (int i = 1; i <= n; ++i) out << PairDialog::Peer{QStringLiteral("guest %1").arg(i), QStringLiteral("%1").arg(i * 111111), i};
      return out;
    };
    PairDialog::State s{QStringLiteral("host"), QStringLiteral("hosting"), {}, {}, peers(4), true, false};
    PairDialog::Hooks h;
    h.state = [&s] { return s; };
    PairDialog dlg(h, {});
    showUp(dlg);
    auto* scroll = find<QScrollArea>(&dlg, "pairGuestScroll");
    QTRY_COMPARE(rowsOf(&dlg).size(), 4);
    const int four = scroll->height();
    s.peers = peers(6);
    dlg.refresh();
    QTRY_COMPARE(rowsOf(&dlg).size(), 6);
    QCOMPARE(scroll->height(), four);
    QTRY_VERIFY2(scroll->widget()->height() > scroll->viewport()->height(), "the rest scroll");
  }

  // A long name elides to the row's room and keeps its whole self in the tooltip, never read as markup.
  void aLongGuestNameElides() {
    const QString name = QStringLiteral("<b>%1</b>").arg(QString(80, QLatin1Char('W')));
    PairDialog::Hooks h;
    h.state = [name] { return PairDialog::State{"host", "hosting", {}, {}, {{name, "123456", 1}}, true}; };
    PairDialog dlg(h, {});
    showUp(dlg);
    auto* label = find<QLabel>(&dlg, "pairPeerName");
    QTest::mouseClick(find<QWidget>(&dlg, "pairGuestHead"), Qt::LeftButton);
    QTRY_VERIFY(label->text().endsWith(QChar(0x2026)));
    QVERIFY(label->fontMetrics().horizontalAdvance(label->text()) <= label->width());
    QVERIFY2(label->toolTip().contains(name.toHtmlEscaped()) && !label->toolTip().contains(name), "escaped in the tip");
    QVERIFY2(dlg.width() <= MODAL_WIDTH + 1, "the window keeps its width");
  }

  // A guest shows its one code with the same tooltip, and no Remove anywhere.
  void aGuestShowsItsCodeAndNoRemove() {
    PairDialog::Hooks h;
    h.state = [] { return PairDialog::State{"guest", "joined", "Host", "424242", {}, true}; };
    PairDialog dlg(h, {});
    showUp(dlg);
    auto* verify = find<QLabel>(&dlg, "pairVerify");
    QTRY_VERIFY(verify->isVisible());
    QCOMPARE(verify->text(), QString("424242"));
    QCOMPARE(verify->toolTip(), QString::fromUtf8(CODE_TIP));
    QCOMPARE(verify->accessibleName(), QString("Verification code 424242"));
    QVERIFY(rowsOf(&dlg).isEmpty() && !find<QPushButton>(&dlg, "pairRemoveGuest"));
  }

  // Let in says the guest is connecting until a refresh sees it among the guests, or the pairing ends.
  void theConnectingNoteClearsOnceTheGuestIsIn() {
    PairDialog::State s{QStringLiteral("host"), QStringLiteral("hosting"), {}, {}, {}, true, false};
    PairDialog::Hooks h;
    h.state = [&s] { return s; };
    int made = 0;
    h.invite = [&made](PairDialog::Made done) { ++made; done(true, made, QStringLiteral("STENCIL-OFFER-1:n%1").arg(made)); };
    h.letIn = [](int, const QString&, PairDialog::Done done) { done(true, QStringLiteral("Andrews-MacBook-Pro")); };
    h.cancelInvite = [](int) {};
    h.inviteOpen = [](int) { return true; };
    PairDialog dlg(h, {});
    showUp(dlg);
    auto* note = find<QLabel>(&dlg, "pairNote");
    // The card just made: one let in earlier may still be leaving.
    const auto letIn = [&dlg] {
      find<QPushButton>(&dlg, "pairInvite")->click();
      const auto newest = [&dlg] {
        const QList<QFrame*> cards = dlg.findChildren<QFrame*>(QStringLiteral("pairInviteCard"));
        return cards.isEmpty() || cards.last()->parentWidget()->isHidden() ? nullptr : cards.last();
      };
      QTRY_VERIFY(newest());
      QFrame* card = newest();
      card->findChild<QLineEdit*>(QStringLiteral("pairAnswerIn"))->setText(QStringLiteral("STENCIL-ANSWER-1:n"));
      card->findChild<QPushButton*>(QStringLiteral("pairLetIn"))->click();
    };
    letIn();
    QCOMPARE(note->text(), QString("Andrews-MacBook-Pro is connecting"));
    QVERIFY(note->isVisible());
    dlg.refresh();
    QVERIFY2(note->isVisible(), "still connecting: no new guest yet");
    s.peers = {{QStringLiteral("Andrews-MacBook-Pro"), QStringLiteral("111111"), 2}};
    dlg.refresh();
    QVERIFY2(note->isHidden() && note->text().isEmpty(), "welcomed: the note is gone");
    letIn();
    QVERIFY(note->isVisible());
    s.status = QStringLiteral("ended");
    dlg.refresh();
    QVERIFY2(note->isHidden(), "the pairing ended: the note is gone");
  }
};

QTEST_MAIN(MainWindowGuiTest)
#include "MainWindow.pairBand.gui.moc"
