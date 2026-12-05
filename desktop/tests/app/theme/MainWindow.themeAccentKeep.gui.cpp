// MainWindow GUI e2e — What is NOT an outside press: the logo itself, and presses inside the box or a nested dialog.
// Shared ground is in themeAccent.gui.hpp, over MainWindow.gui.hpp.
#include "themeAccent.gui.hpp"

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  // What is NOT an outside press: the logo itself (a sticky popover cycles the accent
  // under it), a press inside the box, and a press in a dialog the popover opened.
  // A click on a hovered logo cycles the accent under a theme wipe: the mark it paints stays up through the wipe
  // and after, though the wipe covers it for a while (user report: it vanished and never came back).
  void theLogoStaysThroughAnAccentWipe() {
    const auto motion = withMotion();
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(showWithPicture(win));
    QWidget* fx = win.tools.logoFx;
    QVERIFY(fx);
    QEvent enter(QEvent::Enter);
    QApplication::sendEvent(win.tools.logoBtn, &enter);
    QTRY_VERIFY(fx->isVisible());
    win.parts.theme.cycleAccentPreset();
    QVERIFY2(win.painted.swapping(), "the accent swap runs its wipe");
    for (int i = 0; i < 12; ++i) {
      QTest::qWait(60);
      QVERIFY2(fx->isVisible(), qPrintable(QStringLiteral("the logo's mark gone %1 ms in").arg((i + 1) * 60)));
    }
  }

  void accentPopoverKeepsOpenInsideAndOnItsLogo() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(showWithPicture(win));
    QToolButton* logo = win.tools.logoBtn;
    QVERIFY(logo && win.canvas);
    const QPoint c = logo->rect().center();
    // A toolbar icon that is not the logo, and NOT one the open popover's box covers: a press on a
    // covered icon is a press ON the window (onOpenBox). The SETTINGS cluster's ℹ sits clear of it.
    QToolButton* other = visibleButtonFor(win.parts.popover.state.buttons, win.acts.info);
    QVERIFY2(other, "no visible Help button to press outside on");

    // The logo itself is NOT outside: a left click on it with a STICKY popover up keeps the list open
    // and cycles the accent under it, the ✓ following (browser parity; user report).
    {
      const QString accentBefore = win.settings.accentColor;
      const auto& presets = stencil::gui::accentPresets();
      bool opened = false, stayedOpen = false, cycleArmed = false, cycled = false, stillOpen = false, ticked = false;
      QTimer::singleShot(120, &win, [&] {
        QDialog* pop = win.parts.popover.state.active.data();
        opened = pop && pop->objectName() == QLatin1String("accentPopover") && pop->isVisible();
        const QPoint local = logo->rect().center();
        const QPoint at = logo->mapToGlobal(local);
        QMouseEvent press(QEvent::MouseButtonPress, local, at, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(logo, &press);
        QMouseEvent rel(QEvent::MouseButtonRelease, local, at, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(logo, &rel);
        stayedOpen = win.parts.popover.state.active && !win.parts.popover.state.active->isHidden();
        cycleArmed = win.tools.logoClickTimer->isActive();
        settle([&] { return win.settings.accentColor != accentBefore; }, 320);
        cycled = win.settings.accentColor != accentBefore &&
                 std::any_of(presets.begin(), presets.end(),
                             [&](const auto& a) { return a.key == win.settings.accentColor; });
        stillOpen = win.parts.popover.state.active && !win.parts.popover.state.active->isHidden();
        if (pop) {
          auto* r = pop->findChild<QPushButton*>(QStringLiteral("accentRow-") + win.settings.accentColor);
          ticked = r && r->property("currentAccent").toBool();
        }
        if (win.parts.popover.state.active && !win.parts.popover.state.active->isHidden()) win.parts.popover.state.active->reject();
      });
      QContextMenuEvent ctx(QContextMenuEvent::Mouse, c, logo->mapToGlobal(c));
      QApplication::sendEvent(logo, &ctx);      // blocks in exec until the timer acts
      QVERIFY2(opened, "sticky + logo click: the popover never opened");
      QVERIFY2(stayedOpen, "a left press on the logo must not close its sticky popover");
      QVERIFY2(cycleArmed, "the logo click must still arm the accent cycle");
      QVERIFY2(cycled, "the deferred click must cycle the accent under the open popover");
      QVERIFY2(stillOpen, "the popover must survive the accent change");
      QVERIFY2(ticked, "the popover's tick must follow the cycled accent");
      QVERIFY(!win.parts.popover.state.active);
      auto restore = win.settings;
      restore.accentColor = accentBefore;
      win.applySettings(restore, true);
    }

    // …and the other half of the rule: a press INSIDE the popover, or in a NESTED dialog the popover
    // opened (a confirm, a colour picker), leaves it alone — and Escape still closes it.
    bool insideKept = false, nestedKept = false, escapeClosed = false;
    QTimer::singleShot(120, &win, [&] {
      QDialog* pop = win.parts.popover.state.active.data();
      if (pop) {
        const auto pressAt = [](QWidget* w) {
          const QPoint local = w->rect().center();
          QMouseEvent press(QEvent::MouseButtonPress, local, w->mapToGlobal(local),
                            Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
          QApplication::sendEvent(w, &press);
        };
        pressAt(pop);
        insideKept = win.parts.popover.state.active && !win.parts.popover.state.active->isHidden();
        // A nested dialog on top of the popover: its presses belong to another window.
        auto nested = std::make_unique<QDialog>(pop);
        nested->setObjectName(QStringLiteral("nestedOverPopover"));
        nested->resize(120, 80);
        nested->show();
        QTest::qWait(30);
        pressAt(nested.get());
        nestedKept = win.parts.popover.state.active && !win.parts.popover.state.active->isHidden() &&
                     win.parts.popover.state.active.data() == pop;
        nested->close();
        QTest::qWait(30);
        QTest::keyClick(pop, Qt::Key_Escape);
        escapeClosed = !win.parts.popover.state.active || win.parts.popover.state.active->isHidden();
      }
      if (win.parts.popover.state.active && !win.parts.popover.state.active->isHidden()) win.parts.popover.state.active->reject();
    });
    QContextMenuEvent ctx(QContextMenuEvent::Mouse, c, logo->mapToGlobal(c));
    QApplication::sendEvent(logo, &ctx);
    QVERIFY2(insideKept, "a press INSIDE the popover must not dismiss it");
    QVERIFY2(nestedKept, "a press in a NESTED dialog must not dismiss the popover under it");
    QVERIFY2(escapeClosed, "Escape must still close the popover");
    QVERIFY(!win.parts.popover.state.active);
  }

};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.themeAccentKeep.gui.moc"
