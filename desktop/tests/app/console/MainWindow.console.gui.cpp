// MainWindow GUI e2e — the console window (app/console/ConsoleHost, dialogs/console/ConsoleWindow;
// browser twin ui/console/modal.js): the Data section's first button and the Data menu's first row
// open a non-modal, resizable window that blocks nothing and sits beside another window; a typed
// line answers and /exit closes it; the icon's popover gestures open it compact. Shared ground: MainWindow.gui.hpp.
#include "../../MainWindow.gui.hpp"
#include "ConsoleWindow.hpp"
#include "../../../src/support/console/TypewriterReveal.hpp"

#include <QContextMenuEvent>
#include <QShortcut>
#include <QSizeGrip>
#include <QTemporaryDir>

using stencil::gui::ConsoleWindow;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static ConsoleWindow* consoleOf(MainWindow& win) { return win.parts.console.consoleWindow(); }
  static QString settled(ConsoleWindow* c) {
    c->revealModel().settleNow();
    return c->outputText();
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void theButtonOpensANonModalWindowThatBlocksNothing() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QMenu* dataMenu = nullptr;
    for (QMenu* m : win.menuBar()->findChildren<QMenu*>())
      if (m->actions().contains(win.acts.console)) dataMenu = m;
    QVERIFY2(dataMenu && dataMenu->actions().first() == win.acts.console, "the Data menu leads with the console");
    QVERIFY(!consoleOf(win));
    win.acts.console->trigger();
    ConsoleWindow* console = consoleOf(win);
    QVERIFY2(console && console->isVisible(), "the action opens the console window");
    QVERIFY2(console->isWindow() && console->windowModality() == Qt::NonModal, "a window of its own, non-modal");
    QVERIFY2(!QApplication::activeModalWidget(), "nothing is blocked");
    QVERIFY2(win.parts.popover.state.windows.isEmpty(), "it is not one of the side-by-side windows");
    QVERIFY2(console->minimumSize().width() >= 400 && console->findChild<QSizeGrip*>(), "resizable through its own grip");
    QCOMPARE(console->objectName(), QString("stencilConsoleDialog"));
    // The editor keeps working behind it.
    const QString before = win.settings.themeMode;
    win.acts.theme->trigger();
    QVERIFY2(win.settings.themeMode != before, "the editor's own actions still run with the console up");
    win.acts.console->trigger();
    QTRY_VERIFY2_WITH_TIMEOUT(!console->isVisible(), "a second trigger closes the window, as the browser icon toggles", 3000);
    win.acts.console->trigger();
    QTRY_VERIFY2_WITH_TIMEOUT(consoleOf(win) == console && console->isVisible(), "and a third brings the same window back", 3000);
    console->submit(QStringLiteral("/help"));
    QVERIFY2(settled(console).contains("Commands"), "a typed line answers in the scrollback");
    QVERIFY2(settled(console).contains("/help"), "…the line itself echoed first");
    console->submit(QStringLiteral("/theme dark"));
    QCOMPARE(win.settings.themeMode, QString("dark"));
    QVERIFY2(settled(console).contains("theme: dark"), "a setting word answers with the setting");
    console->submit(QStringLiteral("/nope"));
    QVERIFY2(settled(console).contains("error: unknown command 'nope'"), "an unknown word is an error line");
    console->submit(QStringLiteral("/clear"));
    QVERIFY2(!settled(console).contains("Commands"), "/clear empties the scrollback");
    console->submit(QStringLiteral("/exit"));
    QTRY_VERIFY2(!console->isVisible(), "/exit closes the window");
    beat();
  }

  void itStaysUpBesideAnotherWindow() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.acts.console->trigger();
    ConsoleWindow* console = consoleOf(win);
    QVERIFY(console && console->isVisible());
    bool stillUp = false;
    QTimer::singleShot(200, &win, [&] {
      stillUp = console->isVisible();
      if (QWidget* modal = QApplication::activeModalWidget())
        if (auto* dlg = qobject_cast<QDialog*>(modal)) dlg->reject();
    });
    win.acts.info->trigger();   // the caller waits in the window's loop
    QVERIFY2(stillUp, "another window opening leaves the console where it is");
    QVERIFY2(console->isVisible(), "…and closing it leaves the console too");
    win.parts.console.closeConsole();
    QTRY_VERIFY(!console->isVisible());
    beat();
  }

  // The icon's popover gestures (app/events/popover): a double-click or right-click opens the SAME
  // window as a compact popover under the icon; Escape closes it; a plain click is the full window.
  void aDoubleClickOpensTheConsoleAsTheIconsPopover() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1100, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    auto* icon = qobject_cast<QToolButton*>(win.buttonForAction(win.acts.console));
    QVERIFY2(icon && icon->isVisible(), "the Data section carries the console icon");
    const QPoint hit = icon->rect().center();
    const auto send = [icon, hit](QEvent::Type t) {
      QMouseEvent e(t, QPointF(hit), icon->mapToGlobal(hit), Qt::LeftButton,
                    t == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
      QApplication::sendEvent(icon, &e);
    };
    // The popover's open blocks in its nested loop, so the looks run from timers inside it.
    struct Look { bool popover = false, prompt = false, stillOpen = false, done = false; QSize size; };
    const auto watch = [&win](Look& look) {
      QTimer::singleShot(300, &win, [&win, &look] {
        ConsoleWindow* c = consoleOf(win);
        look.popover = c && win.parts.popover.state.active == c && !c->isWindow() && win.parts.popover.state.overlay;
        look.size = win.parts.popover.state.overlay ? win.parts.popover.state.overlay->size() : QSize();
        look.prompt = c && QApplication::focusWidget() == c->promptField();
      });
      QTimer::singleShot(1500, &win, [&win, &look] {
        ConsoleWindow* c = consoleOf(win);
        look.stillOpen = c && win.parts.popover.state.active == c && c->isVisible();
        if (c) QTest::keyClick(c->promptField(), Qt::Key_Escape);
        look.done = true;
      });
    };
    Look dbl;
    watch(dbl);
    send(QEvent::MouseButtonPress);
    send(QEvent::MouseButtonRelease);
    send(QEvent::MouseButtonDblClick);
    send(QEvent::MouseButtonRelease);
    settle([&] { return dbl.done; }, 4000);
    QVERIFY2(dbl.popover, "a double-click opens the console in the icon's popover shape");
    QVERIFY2(dbl.size.width() <= 420 && dbl.size.height() <= 560 && !dbl.size.isEmpty(), "inside the popover cap");
    QVERIFY2(dbl.prompt, "the prompt takes the keys");
    QVERIFY2(dbl.stillOpen, "and it stays open: the trailing release toggles nothing");
    ConsoleWindow* console = consoleOf(win);
    QTRY_VERIFY2(!console->isVisible() && !win.parts.popover.state.active, "Escape closes the popover");
    QVERIFY2(console->isWindow(), "the window is its own again once the popover is down");
    const auto shortcuts = console->findChildren<QShortcut*>().size();   // its own: no run holds the window

    send(QEvent::MouseButtonPress);
    send(QEvent::MouseButtonRelease);
    QTRY_VERIFY2_WITH_TIMEOUT(console->isVisible() && console->isWindow() && !win.parts.popover.state.active, "a single click opens the full window", 3000);
    QVERIFY2(console->width() >= 420 && console->findChild<QSizeGrip*>()->isVisibleTo(console), "full size, grip back");

    // A popover gesture over the full window re-shapes it, as another icon's does.
    Look ctx;
    watch(ctx);
    QContextMenuEvent menu(QContextMenuEvent::Mouse, hit, icon->mapToGlobal(hit));
    QApplication::sendEvent(icon, &menu);
    settle([&] { return ctx.done; }, 4000);
    QVERIFY2(ctx.popover && ctx.stillOpen, "a right-click with the full window up opens the popover");
    QTRY_VERIFY(!console->isVisible() && !win.parts.popover.state.active);
    QCOMPARE(console->findChildren<QShortcut*>().size(), shortcuts);   // each run's chords leave with it
    QVERIFY2(console->outputText().startsWith("Console"), "one transcript throughout");
    // installHoverShimmer marks what it sweeps (ShimmerOverlay has no Q_OBJECT for findChildren).
    QVERIFY2(!console->promptField()->property("_shimmer").toBool(), "the prompt wears no hover sweep in either shape");
    beat();
  }

  void theEditsRunThroughTheAppliers() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    CanvasWidget* canvas = openLoaded(win);
    QTRY_VERIFY_WITH_TIMEOUT(canvas->hasImage(), 5000);
    win.acts.console->trigger();
    ConsoleWindow* console = consoleOf(win);
    QVERIFY(console);
    console->submit(QStringLiteral("/rotate 1"));
    QCOMPARE(canvas->getRotationQuarters(), 1);
    QVERIFY2(canvas->canUndo(), "a console edit is one undo step");
    console->submit(QStringLiteral("/undo"));
    QCOMPARE(canvas->getRotationQuarters(), 0);
    console->submit(QStringLiteral("/status"));
    // The picture is page-cropped on load, so only its height is the file's own.
    QVERIFY2(settled(console).contains("image: stencil_e2e_input.png (") && settled(console).contains("x160 px"), "the status line names the picture");
    console->submit(QStringLiteral("/filter bw"));
    QCOMPARE(win.settings.imageFilter, QString("bw"));
    console->submit(QStringLiteral("/color #ff0000"));
    QCOMPARE(win.settings.defaultColor, QString("#ff0000"));
    beat();
  }

  // `/apply <path>` reads the user's layout file (a .stc @layout never reads one).
  void applyDrawsALayoutFileFromItsPath() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    CanvasWidget* canvas = openLoaded(win);
    QTRY_VERIFY_WITH_TIMEOUT(canvas->hasImage(), 5000);
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("notes.json"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    // The picture's own size, and no lines yet: neither the mismatch nor the combine question is asked.
    QVERIFY(canvas->allLines().empty());
    f.write(QStringLiteral(R"({"imageWidth":%1,"imageHeight":%2,"lines":[{"points":[{"x":2,"y":2},{"x":15,"y":10}]}]})")
                .arg(canvas->imageWidth()).arg(canvas->imageHeight()).toUtf8());
    f.close();
    win.acts.console->trigger();
    ConsoleWindow* console = consoleOf(win);
    QVERIFY(console);
    console->submit(QStringLiteral("/apply ") + path);
    QTRY_COMPARE(static_cast<int>(canvas->getLines().size()), 1);
    QTRY_VERIFY(settled(console).contains(QStringLiteral("layout drawn")));
    console->submit(QStringLiteral("/apply ") + dir.filePath(QStringLiteral("missing.json")));
    QTRY_VERIFY(settled(console).contains(QStringLiteral("no layout file at")));
    beat();
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.console.gui.moc"
