// MainWindow GUI e2e — A modal opened from a toolbar button and closed by Escape with the pointer inside it leaves the
// opener at rest: the click's Enter hovered it, the modal took the pointer, and no Leave came. The browser re-hit-tests
// on close; here support/modal/hoverResync.cpp re-syncs every widget against the real pointer.
#include "../../MainWindow.gui.hpp"
#include "skinPrefs.hpp"

#include <QDir>

namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  // Hovered as the press left it, then the modal opened, the pointer moved inside it, and Escape closed it.
  static void openAndEscape(QAction* act, QWidget* opener) {
    const QPointF at(opener->rect().center());
    opener->setAttribute(Qt::WA_UnderMouse, true);
    QEnterEvent enter(at, at, opener->mapToGlobal(at));
    QCoreApplication::sendEvent(opener, &enter);
    opener->update();
    bool closed = false;
    QTimer::singleShot(150, opener, [&closed] {
      QWidget* modal = QApplication::activeModalWidget();
      if (!modal) return;
      QCursor::setPos(modal->mapToGlobal(modal->rect().center()));
      QTest::keyClick(modal, Qt::Key_Escape);
      closed = true;
    });
    act->trigger();
    QTRY_VERIFY2(closed, "the modal never opened");
    QTRY_VERIFY_WITH_TIMEOUT(!QApplication::activeModalWidget(), 2000);
    QTest::qWait(150);
  }

  static void checkOpeners(const char* skin) {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1300, 820);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    if (QLatin1String(skin) == QLatin1String("vice")) win.parts.theme.toggleVice(false);
    QTest::qWait(50);
    const QList<QPair<QString, QAction*>> openers{
        {"shortcuts", win.acts.shortcuts}, {"settings", win.acts.settings}, {"info", win.acts.info}};
    for (const auto& [name, act] : openers) {
      QWidget* opener = win.buttonForAction(act);
      QVERIFY2(opener && opener->isVisible(), qPrintable(name + ": no toolbar button"));
      QCursor::setPos(win.mapToGlobal(QPoint(win.width() / 2, win.height() - 40)));
      const QImage rest = opener->grab().toImage();
      openAndEscape(act, opener);
      QVERIFY2(!opener->underMouse(), qPrintable(name + ": the opener still holds the pointer"));
      QVERIFY2(!opener->hasFocus(), qPrintable(name + ": the close handed the opener a focus ring"));
      const QImage after = opener->grab().toImage();
      const QByteArray dir = qgetenv("STENCIL_TIP_SHOTS");
      if (!dir.isEmpty() && name == "shortcuts")
        win.grab(QRect(opener->mapTo(&win, QPoint(-40, -30)), opener->size() + QSize(80, 60)))
            .save(QDir(QString::fromUtf8(dir)).filePath(QStringLiteral("opener-after-escape-%1-desktop.png").arg(skin)));
      QVERIFY2(after == rest, qPrintable(name + ": the opener is not painted at rest after the close"));
    }
    if (support::isVice()) win.parts.theme.toggleVice(false);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }
  void cleanup() { stencil::gui::fileStore::saveSkin({}); }
  void openersRestAfterEscape() { checkOpeners("default"); }
  void openersRestAfterEscapeUnderVice() { checkOpeners("vice"); }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.openerAfterEscape.gui.moc"
