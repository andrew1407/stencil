// MainWindow GUI e2e — the vice skin's windows (browser css/vice/windows.css, ground.css): the console is the home
// computer's boot screen, its banner over a blue field in a violet border and a black edge, an error's prefix printed
// in reverse; the hovered mark tips in a pink glow; a menu and the help box are sheer windows.
#include "../../MainWindow.gui.hpp"
#include "ConsoleWindow.hpp"
#include "skinPrefs.hpp"
#include "../../../src/support/console/TypewriterReveal.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"
#include "../../../src/support/tip/AppTooltip.hpp"
#include "../../../src/support/vice/inks.hpp"

#include <QLabel>
#include <QMenuBar>
#include <QPlainTextEdit>
#include <QTextBlock>

using stencil::gui::ConsoleWindow;
namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static void dress(MainWindow& win) {
    win.settings.themeMode = "light";
    win.settings.motionMode = "water";
    win.settings.drawingAnimations = "particles";
    win.settings.accentColor = "grass";
    win.applySettings(win.settings, /*persist=*/true);
    QTest::qWait(30);
    QTest::keyClicks(QApplication::focusWidget() ? QApplication::focusWidget() : &win, QStringLiteral("bewisenovice"));
  }
  static int count(const QImage& img, const std::function<bool(const QColor&)>& is) {
    int n = 0;
    for (int y = 0; y < img.height(); ++y)
      for (int x = 0; x < img.width(); ++x) n += is(img.pixelColor(x, y));
    return n;
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }
  void cleanup() {
    if (support::isVice()) { support::setSkin(support::Skin::DEFAULT); support::applyViceLook(false); }
  }

  void theConsoleIsTheBootScreen() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    dress(win);
    QVERIFY(support::isVice());
    win.acts.console->trigger();
    ConsoleWindow* console = win.parts.console.consoleWindow();
    QVERIFY(console && console->isVisible());
    auto* banner = console->findChild<QLabel*>("consoleBanner");
    QVERIFY2(banner && banner->isVisible() && banner->text() == "****  STENCIL CONSOLE  ****", "the banner heads the screen");
    QCOMPARE(banner->alignment() & Qt::AlignHCenter, Qt::AlignHCenter);
    console->print({{QStringLiteral("error: no such command"), support::ConsoleKind::ERROR, 7}});
    console->revealModel().settleNow();
    QTest::qWait(30);
    auto* out = console->findChild<QPlainTextEdit*>("consoleOutput");
    const QTextBlock last = out->document()->lastBlock();
    QTextCursor at(last);
    at.setPosition(last.position() + 2);
    QCOMPARE(at.charFormat().background().color(), QColor(support::VC_C64_INK));
    QCOMPARE(at.charFormat().foreground().color(), QColor(support::VC_C64_SCREEN));
    at.setPosition(last.position() + 10);
    QCOMPARE(at.charFormat().foreground().color(), QColor(support::VC_C64_INK));

    auto* box = console->findChild<QFrame*>("consoleBox");
    const QImage shot = box->grab().toImage();
    QCOMPARE(shot.pixelColor(1, shot.height() / 2).lightness() < 20, true);   // the 3px black edge
    QCOMPARE(shot.pixelColor(10, shot.height() / 2), QColor(support::VC_C64_INK));   // the 16px border
    QVERIFY2(count(shot, [](const QColor& c) { return c == QColor(support::VC_C64_SCREEN); }) > shot.width() * shot.height() / 3,
             "the blue screen");
    console->close();

    support::setSkin(support::Skin::DEFAULT);
    support::applyViceLook(false);
    console->repaintAll();
    QVERIFY2(!banner->isVisible(), "off, the banner leaves");
  }

  void theHoveredMarkTipsInAPinkGlow() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    dress(win);
    QVERIFY(support::isVice());
    QEvent enter(QEvent::Enter);
    QApplication::sendEvent(win.tools.logoBtn, &enter);
    QWidget* fx = win.findChild<QWidget*>("logoHoverFx");
    QTRY_VERIFY_WITH_TIMEOUT(fx && fx->isVisible(), 1000);
    QTest::qWait(250);
    const QColor pink = support::viceTokensNow().pink;
    const QImage lit = fx->grab().toImage();
    const int glow = count(lit, [&](const QColor& c) {
      return c.alpha() > 20 && std::abs(c.red() - pink.red()) < 40 && std::abs(c.blue() - pink.blue()) < 40 && c.green() < pink.green() + 30;
    });
    QVERIFY2(glow > 40, qPrintable(QString("the glow is the pink: %1 px").arg(glow)));
    QVERIFY2(count(lit, [](const QColor& c) { return c.alpha() > 0 && qGray(c.rgb()) < 12; }) > 20, "on its hard black drop");
    QEvent leave(QEvent::Leave);
    QApplication::sendEvent(win.tools.logoBtn, &leave);
  }

  void aMenuAndTheHelpBoxAreSheer() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    dress(win);
    QVERIFY(support::isVice());
    QMenu* menu = win.menuBar()->actions().first()->menu();
    QVERIFY(menu);
    menu->popup(win.mapToGlobal(QPoint(40, 60)));
    QTRY_VERIFY_WITH_TIMEOUT(menu->isVisible(), 1000);
    QVERIFY2(menu->testAttribute(Qt::WA_TranslucentBackground), "the menu's slate is 97%: its window is sheer");
    const QImage shot = menu->grab().toImage();
    QVERIFY2(count(shot, [](const QColor& c) { return c.alpha() > 0 && c.alpha() < 255; }) > 100, "…and paints so");
    menu->hide();

    stencil::gui::AppTooltip* tip = stencil::gui::appTooltip();
    QWidget* owner = win.tools.logoBtn;
    tip->showFor(owner, QStringLiteral("Zoom In (Ctrl+=)"), owner->mapToGlobal(owner->rect().center()));
    QTRY_VERIFY_WITH_TIMEOUT(tip->isVisible(), 2000);
    QVERIFY2(tip->testAttribute(Qt::WA_TranslucentBackground), "the help box is a sheer band");
    QTest::qWait(400);
    const QImage band = tip->grab().toImage();
    const QColor ground = band.pixelColor(2, band.height() - 2);
    QVERIFY2(ground.alpha() > 200 && ground.alpha() < 240, qPrintable(QString("its black at 88%: %1").arg(ground.alpha())));
    tip->dropTip();
    support::setSkin(support::Skin::DEFAULT);
    support::applyViceLook(false);
    QVERIFY2(!menu->testAttribute(Qt::WA_TranslucentBackground), "off, the menu is given back");
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.viceWindows.gui.moc"
