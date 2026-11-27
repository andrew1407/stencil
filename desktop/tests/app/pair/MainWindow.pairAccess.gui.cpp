// MainWindow GUI e2e — a guest's access (contracts/pair §6b): two windows over a loopback link, the host
// making the guest a viewer — its tip's status line says so, its editing actions grey with the view-only
// reason and its canvas is read-only — then an editor again, everything back; every other way in (a dropped
// script, the console, the blank's colour, undo, the page and formulas) refusing with that reason; and the Pairing window's
// Viewer / Editor select before a card's Cancel and before a guest's code, each telling its hook.
#include "../../MainWindow.gui.hpp"
#include "PairDialog.hpp"
#include "consoleCommands.hpp"
#include "../../../src/app/pair/PairController.hpp"
#include "../../../src/app/pair/PairTarget.hpp"
#include "../remote/coEditGui.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QLineEdit>
#include <QHBoxLayout>
#include <QTemporaryDir>

using namespace stencil::gui;
namespace pair = stencil::net::pair;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static bool waitFor(const std::function<bool()>& ready, int ms = 5000) {
    QElapsedTimer t;
    t.start();
    while (!ready() && t.elapsed() < ms) QTest::qWait(20);
    return ready();
  }

  // `host` shares its open local project (a white picture, or a blank); `guest` joins it over a loopback link.
  static bool pairUp(MainWindow& host, MainWindow& guest, bool blank = false) {
    PairFollow::writeOn(true);
    if (blank) host.parts.sourceOpener.createBlankImage(QColor("#ffffff"), 200, 150);
    else host.loadImageWithLayout(QImage::fromData(stencil::guitest::pngOf(Qt::white)), stencil::guitest::layoutOf({}));
    if (!blank) host.projectHost.createLocalProject(QStringLiteral("access %1").arg(QDateTime::currentMSecsSinceEpoch()), false);
    bool hosted = false, joined = false;
    host.pairing->host({}, [&hosted](bool ok, QString) { hosted = ok; });
    if (!waitFor([&hosted] { return hosted; })) return false;
    const auto [hostEnd, guestEnd] = pair::loopbackPair(nullptr);
    pair::PairHost::LinkOptions opts;
    opts.access = [] { return QStringLiteral("edit"); };   // an editor guest, as an edit invite makes it
    opts.secret = QStringLiteral("gui-secret");
    host.pairing->addGuestLink(hostEnd, opts);
    guest.pairing->join(guestEnd, opts.secret, [&joined](bool ok, QString) { joined = ok; });
    return waitFor([&] { return joined && guest.canvas->hasImage(); });
  }

  static bool saysViewOnly(MainWindow& w) {
    const QLabel* t = w.notify->toasts()->lastToast();
    return t && t->text().contains(QStringLiteral("View only"));
  }

  // A file dropped as Qt routes a drag: to the window, an enter first so it is the drag's target.
  static void dropFile(MainWindow& win, const QString& path) {
    QMimeData mime;
    mime.setUrls({QUrl::fromLocalFile(path)});
    const QPoint at(120, 300);
    QDragMoveEvent enter(QPointF(at), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier, QEvent::DragEnter);
    QApplication::sendEvent(win.windowHandle(), &enter);
    QDropEvent drop(QPointF(at), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(win.windowHandle(), &drop);
  }

  static QString consoleSays(MainWindow& w, const QString& line) {
    ConsoleContext ctx{w.parts.console, false};
    QString said;
    runConsoleLine(ctx, line, [&said](const stencil::support::ConsoleOutput& out) { said = out.lines.isEmpty() ? QString() : out.lines.first().text; });
    return said;
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void aViewerIsToldAndLockedThenFreed() {
    MainWindow host(nullptr, false), guest(nullptr, false);
    host.show();
    guest.show();
    QVERIFY(pairUp(host, guest));
    const int id = host.pairing->state().peers.first().id;
    const QList<QAction*> watched{guest.acts.crop, guest.acts.rotateLeft, guest.acts.undo, guest.acts.description, guest.acts.script};
    QList<bool> before;
    for (QAction* a : watched) before << a->isEnabled();
    QVERIFY(host.pairing->setGuestAccess(id, QStringLiteral("view")));
    QVERIFY2(waitFor([&] { return guest.pairing->state().access == QLatin1String("view"); }), "the guest hears it views");
    QVERIFY2(waitFor([&] { return guest.acts.pair->toolTip().contains(QStringLiteral("Connected as a client · viewer")); }),
             "its status line says so");
    for (QAction* a : {guest.acts.crop, guest.acts.rotateLeft, guest.acts.undo, guest.acts.description}) {
      QVERIFY2(!a->isEnabled(), qPrintable(a->text()));
      QCOMPARE(a->property(TIP_REASON_PROPERTY).toString(), QString::fromUtf8(pairTarget::VIEW_ONLY));
    }
    QVERIFY2(guest.canvas->compareReadOnly(), "its canvas takes no edit");
    QVERIFY2(!host.canvas->compareReadOnly() && host.acts.crop->isEnabled(), "the host is untouched");
    QVERIFY(host.pairing->setGuestAccess(id, QStringLiteral("edit")));
    QVERIFY(waitFor([&] { return guest.pairing->state().access == QLatin1String("edit"); }));
    QVERIFY(waitFor([&] { return guest.acts.crop->isEnabled(); }));
    QVERIFY(!guest.canvas->compareReadOnly());
    for (qsizetype i = 0; i < watched.size(); ++i) QVERIFY2(watched[i]->isEnabled() == before[i], qPrintable(watched[i]->text() + " is as it was"));
    QVERIFY(guest.acts.pair->toolTip().contains(QStringLiteral("Connected as a client · editor")));
    QVERIFY(guest.acts.crop->property(TIP_REASON_PROPERTY).toString() != QString::fromUtf8(pairTarget::VIEW_ONLY));
    host.pairing->leave();
  }

  // The ways in that are not a greyed control: each changes nothing on a viewer's host project and says
  // why, the host's copy untouched; made an editor, the same ones edit.
  void aViewersOtherDoorsRefuseThenEditAsAnEditor() {
    MainWindow host(nullptr, false), guest(nullptr, false);
    guest.resize(1000, 700);
    host.show();
    guest.show();
    QVERIFY(pairUp(host, guest, /*blank=*/true));
    QVERIFY(waitFor([&] { return !guest.projectHost.docSource.blankColor.isEmpty(); }));
    const QString viewOnly = QString::fromUtf8(pairTarget::VIEW_ONLY);
    QTemporaryDir dir;
    const QString script = dir.filePath(QStringLiteral("tint.stc"));
    QFile f(script);
    QVERIFY(f.open(QIODevice::WriteOnly) && f.write("@filter bw\n") > 0);
    f.close();
    guest.canvas->commitLines({stencil::guitest::lineAt(20)});   // a step of its own, while it may still edit
    QVERIFY(waitFor([&] { return host.canvas->allLines().size() == 1; }));
    const int id = host.pairing->state().peers.first().id;
    QVERIFY(host.pairing->setGuestAccess(id, QStringLiteral("view")));
    QVERIFY(waitFor([&] { return guest.canvas->compareReadOnly(); }));

    dropFile(guest, script);
    QVERIFY2(saysViewOnly(guest) && guest.settings.imageFilter == QLatin1String("none"), "a dropped script runs nothing and says why");
    guest.parts.scriptHost.runScriptFromFile(script);
    QCOMPARE(guest.settings.imageFilter, QStringLiteral("none"));   // a script by any other door
    QCOMPARE(consoleSays(guest, QStringLiteral("/filter sepia")), QStringLiteral("error: ") + viewOnly);
    QCOMPARE(consoleSays(guest, QStringLiteral("/undo")), QStringLiteral("error: ") + viewOnly);
    QCOMPARE(guest.settings.imageFilter, QStringLiteral("none"));
    guest.projectHost.flows.applyBlankColor(QColor("#ff0000"));
    QCOMPARE(guest.canvas->getOriginalImage().pixelColor(5, 5), QColor("#ffffff"));
    QVERIFY2(saysViewOnly(guest), "a refused recolour says why");
    QVERIFY(!guest.nameBar.blankColorBtn->isEnabled());
    QCOMPARE(guest.nameBar.blankColorBtn->property(TIP_REASON_PROPERTY).toString(), viewOnly);
    // The page and formulas ride the layout push: greyed, and a pick by any door snaps back to the host's.
    QVERIFY(!guest.units.pageSize->isEnabled() && !guest.tools.allowFormulas->isEnabled() && !guest.tools.formulaX->isEnabled());
    QCOMPARE(guest.units.pageSize->property(TIP_REASON_PROPERTY).toString(), viewOnly);
    const QString page = guest.settings.pageSize, other = page == QLatin1String("A5") ? QStringLiteral("A4") : QStringLiteral("A5");
    QCOMPARE(consoleSays(guest, QStringLiteral("/format ") + other), QStringLiteral("error: ") + viewOnly);
    guest.units.pageSize->setCurrentIndex(guest.units.pageSize->findData(other));
    QVERIFY(guest.settings.pageSize == page && guest.pageSizeValue() == page);
    guest.tools.formulaX->setText(QStringLiteral("x + 1"));
    guest.parts.view.validateAndApplyFormulas();
    QVERIFY(guest.settings.formulaX != QLatin1String("x + 1") && guest.tools.formulaX->text() == guest.settings.formulaX);
    guest.canvas->undo();
    QCOMPARE(int(guest.canvas->allLines().size()), 1);
    QCOMPARE(guest.acts.undo->property(TIP_REASON_PROPERTY).toString(), viewOnly);
    QTest::qWait(300);   // nothing of it was on its way to the host
    QVERIFY2(host.canvas->allLines().size() == 1 && host.settings.imageFilter == QLatin1String("none") &&
                 host.canvas->getOriginalImage().pixelColor(5, 5) == QColor("#ffffff"), "the host's project is as it was");

    QVERIFY(host.pairing->setGuestAccess(id, QStringLiteral("edit")));
    QVERIFY(waitFor([&] { return !guest.canvas->compareReadOnly(); }));
    QVERIFY(guest.nameBar.blankColorBtn->isEnabled() && guest.units.pageSize->isEnabled() && guest.tools.allowFormulas->isEnabled());
    guest.projectHost.flows.applyBlankColor(QColor("#ff0000"));
    QCOMPARE(guest.canvas->getOriginalImage().pixelColor(5, 5), QColor("#ff0000"));
    dropFile(guest, script);
    QVERIFY2(waitFor([&] { return guest.settings.imageFilter != QLatin1String("none"); }), "the dropped script runs");
    const QString dropped = guest.settings.imageFilter;
    QCOMPARE(consoleSays(guest, QStringLiteral("/filter sepia")), QStringLiteral("filter: sepia"));
    QVERIFY(guest.settings.imageFilter != dropped);
    QCOMPARE(consoleSays(guest, QStringLiteral("/undo")), QStringLiteral("undone"));
    QCOMPARE(guest.settings.imageFilter, dropped);
    host.pairing->leave();
  }

  void theWindowsSelectsSitBeforeCancelAndTheCodeAndTellTheirHooks() {
    PairDialog::State s{QStringLiteral("host"), QStringLiteral("hosting"), {}, {}, {}, true, false};
    PairDialog::Hooks h;
    h.state = [&s] { return s; };
    h.invite = [](PairDialog::Made done) { done(true, 7, QStringLiteral("STENCIL-OFFER-1:a")); };
    h.cancelInvite = [](int) {};
    h.inviteOpen = [](int) { return true; };
    QList<QPair<int, QString>> invites, guests;
    h.setInviteAccess = [&invites](int id, const QString& a) { invites << qMakePair(id, a); };
    h.setGuestAccess = [&guests](int id, const QString& a) { guests << qMakePair(id, a); };
    PairDialog dlg(h, {});
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));
    dlg.findChild<QPushButton*>(QStringLiteral("pairInvite"))->click();
    QTRY_VERIFY(dlg.findChild<QFrame*>(QStringLiteral("pairInviteCard")));
    auto* card = dlg.findChild<QFrame*>(QStringLiteral("pairInviteCard"));
    auto* cancel = card->findChild<QPushButton*>(QStringLiteral("pairCancelInvite"));
    auto* combo = card->findChild<QComboBox*>(QStringLiteral("pairAccess"));
    QVERIFY2(combo && combo->currentData().toString() == QLatin1String("view"), "a new guest is a viewer unless chosen");
    QTRY_COMPARE(combo->height(), cancel->height());   // as tall as the buttons beside it, once the card has landed (user report)
    QHBoxLayout* line = nullptr;
    for (QHBoxLayout* l : card->findChildren<QHBoxLayout*>()) if (l->indexOf(cancel) >= 0) line = l;
    QVERIFY2(line && line->indexOf(combo) >= 0 && line->indexOf(combo) < line->indexOf(cancel), "Viewer / Editor before Cancel");
    combo->setCurrentIndex(combo->findData(QStringLiteral("edit")));
    emit combo->activated(combo->currentIndex());
    QCOMPARE(invites, (QList<QPair<int, QString>>{{7, QStringLiteral("edit")}}));
    s.peers = {{QStringLiteral("Ann"), QStringLiteral("123456"), 3, QStringLiteral("view")}};
    dlg.refresh();
    QTRY_VERIFY(dlg.findChild<QFrame*>(QStringLiteral("pairPeerRow")));
    auto* row = dlg.findChild<QFrame*>(QStringLiteral("pairPeerRow"));
    auto* rowCombo = row->findChild<QComboBox*>(QStringLiteral("pairAccess"));
    QCOMPARE(rowCombo->currentData().toString(), QString("view"));
    auto* rowCode = row->findChild<QLabel*>(QStringLiteral("pairPeerCode"));
    row->layout()->activate();
    const int gap = rowCode->geometry().left() - rowCombo->geometry().right() - 1;
    QVERIFY2(gap >= 0 && gap <= 4, "Viewer / Editor right before the code, the two read as a pair");
    rowCombo->setCurrentIndex(rowCombo->findData(QStringLiteral("edit")));
    emit rowCombo->activated(rowCombo->currentIndex());
    QCOMPARE(guests, (QList<QPair<int, QString>>{{3, QStringLiteral("edit")}}));
    s.peers.first().access = QStringLiteral("edit");
    dlg.refresh();
    QCOMPARE(dlg.findChild<QFrame*>(QStringLiteral("pairPeerRow")), row);   // kept: only the select follows
  }
};

QTEST_MAIN(MainWindowGuiTest)
#include "MainWindow.pairAccess.gui.moc"
