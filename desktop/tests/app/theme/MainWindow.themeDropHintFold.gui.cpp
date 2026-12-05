// MainWindow GUI e2e — the drop hint's fold against the browser's (js/ui/canvas/dropHintFit.js, css/layout/canvas/frame.css):
// shown only on an empty editor and only whole; folded, it closes to nothing and the canvas grows into its room.
#include "../../MainWindow.gui.hpp"
#include "../../../src/app/setup/DropHintFold.hpp"
#include "skinPrefs.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"

#include <QScrollArea>

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static QRect viewport(MainWindow& win) { return QRect(win.scroll->mapTo(&win, QPoint()), win.scroll->size()); }
  // What is left between the readout's foot and the column's own (inside the layout's margins).
  static int footRoom(MainWindow& win) {
    const QRect column = win.centralLayout->contentsRect();
    QWidget* central = win.scroll->parentWidget();
    return column.bottom() - win.status->mapTo(central, QPoint(0, win.status->height() - 1)).y();
  }
  static void save(MainWindow& win, const QString& name) {
    if (qEnvironmentVariableIsSet("STENCIL_COMPARE_DIR")) win.grab().save(qEnvironmentVariable("STENCIL_COMPARE_DIR") + '/' + name);
  }
  static void dressVice(MainWindow& win) {
    win.settings.motionMode = "water";
    win.applySettings(win.settings, /*persist=*/true);
    QTest::qWait(30);
    QTest::keyClicks(QApplication::focusWidget() ? QApplication::focusWidget() : &win, QStringLiteral("bewisenovice"));
    QTest::qWait(300);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }
  void cleanup() {
    if (stencil::support::isVice()) stencil::support::applyViceLook(false);
    stencil::support::setSkin(stencil::support::Skin::DEFAULT);
  }

  void theHintIsTheEmptyEditorsOnly() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1400, 900);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QTest::qWait(100);
    QVERIFY(!win.canvas->hasImage());
    QVERIFY2(win.tools.dropHint->isVisible() && win.tools.dropHintSlot->height() > 20, "an empty editor shows the hint");
    save(win, "drop-hint-empty-desktop.png");
    const QRect before = viewport(win);
    win.openPathFromOS(guiTestImage());
    QTRY_VERIFY(win.canvas->hasImage());
    QTest::qWait(100);
    QVERIFY2(!win.tools.dropHint->isVisible() && win.tools.dropHintSlot->height() == 0, "a picture open folds the hint away");
    // The read-out takes the hint's place in the one slot (frame.css .canvas-foot): the canvas keeps the difference.
    QVERIFY2(viewport(win).bottom() >= before.bottom(), "the canvas shrank as the read-out took the hint's place");
    QVERIFY2(footRoom(win) <= 8, qPrintable(QStringLiteral("%1px left under the readout").arg(footRoom(win))));
    save(win, "drop-hint-image-desktop.png");
  }

  // dropHintFit.js: at a width that would need a third line the hint folds whole, and returns once it fits again.
  void aHintPastTwoLinesFolds() {
    for (const bool vice : {false, true}) {
      MainWindow win(nullptr, /*restoreLast=*/false);
      win.resize(1400, 900);
      win.show();
      QVERIFY(QTest::qWaitForWindowExposed(&win));
      if (vice) dressVice(win);
      if (win.canvas->hasImage()) win.canvas->clearImage();   // the skin's word types over single-key commands
      QTest::qWait(150);
      QCOMPARE(stencil::support::isVice(), vice);
      QVERIFY2(win.tools.dropHintFold->fits() && win.tools.dropHint->isVisible(), "an empty editor wide enough shows the hint");
      win.tools.dropHintSlot->setMaximumWidth(260);   // a canvas column narrower than the window's floor allows
      QTest::qWait(150);
      QVERIFY2(!win.tools.dropHintFold->fits(), qPrintable(QStringLiteral("still fits at %1px").arg(win.tools.dropHintSlot->width())));
      QVERIFY2(!win.tools.dropHint->isVisible() && win.tools.dropHintSlot->height() == 0, "a hint past two lines folds away, never clipped");
      QVERIFY2(footRoom(win) <= 8, qPrintable(QStringLiteral("%1px left under the readout").arg(footRoom(win))));
      if (vice) save(win, "drop-hint-narrow-desktop.png");
      win.tools.dropHintSlot->setMaximumWidth(QWIDGETSIZE_MAX);
      QTest::qWait(150);
      QVERIFY2(win.tools.dropHint->isVisible(), "wide again, the hint returns");
    }
  }

  // With a picture open the column is the canvas's down to the readout, under vice as plain (the browser's 0px).
  void theCanvasFillsItsColumn() {
    for (const bool vice : {false, true}) {
      MainWindow win(nullptr, /*restoreLast=*/false);
      openLoaded(win);
      if (vice) dressVice(win);
      QCOMPARE(stencil::support::isVice(), vice);
      win.resize(1400, 900);
      QTest::qWait(250);
      QVERIFY(win.canvas->hasImage());
      QVERIFY2(footRoom(win) <= 8, qPrintable(QStringLiteral("%1px left under the readout (vice %2)").arg(footRoom(win)).arg(vice)));
      QVERIFY2(win.minimumSizeHint().height() < 700, qPrintable(QStringLiteral("the window asks for %1px").arg(win.minimumSizeHint().height())));
      if (vice) save(win, "canvas-height-desktop.png");
    }
  }

  // An open swaps the hint for the read-out in one beat (browser .canvas-foot): the canvas a picture arrives on never
  // grows under it after the arrival has measured it.
  void anOpenSwapsTheSlotInOneBeat() {
    const QByteArray held = qgetenv("STENCIL_NO_ANIM");
    qputenv("STENCIL_NO_ANIM", "");
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1400, 900);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QTest::qWait(100);
    win.openPathFromOS(guiTestImage());
    QVERIFY(QTest::qWaitFor([&] { return win.canvas->hasImage(); }, 2000));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
    QList<int> canvas, slot;
    for (int i = 0; i < 30; ++i) {
      canvas << win.scroll->height();
      slot << win.tools.dropHintSlot->height();
      QTest::qWait(16);
    }
    qputenv("STENCIL_NO_ANIM", held);
    QVERIFY(win.canvas->hasImage());
    QVERIFY2(std::all_of(slot.begin(), slot.end(), [](int h) { return h == 0; }), "the hint folded over frames");
    QVERIFY2(std::all_of(canvas.begin(), canvas.end(), [&](int h) { return h == canvas.first(); }), "the canvas moved after the open");
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.themeDropHintFold.gui.moc"
