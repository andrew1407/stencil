// MainWindow GUI e2e — The retrowave skin's windows: a control scrolled out of the settings list lights nothing over the
// footer, a popover and a side-by-side window wear their light, and (opt-in, STENCIL_GUI_SHOTS=<dir>) the window, its dialogs, the canvas readout and the open formula
// fields photographed at the browser comparison's 1000×620 for a side-by-side with the browser's own.
#include "../../MainWindow.gui.hpp"
#include "skinPrefs.hpp"
#include "iconSet.hpp"
#include "CanvasTooltip.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"
#include "../../../src/support/retrowave/frames.hpp"

#include <QApplication>
#include <QMenu>
#include <QDialog>
#include <QPushButton>
#include <QScopeGuard>
#include <QTimer>
#include <QToolButton>

#include <functional>

namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private:
  static bool shown(MainWindow& win) {
    win.resize(1000, 760);
    win.show();
    return QTest::qWaitForWindowExposed(&win);
  }
  static void type(MainWindow& win, const QString& word) {
    QWidget* to = QApplication::focusWidget() ? QApplication::focusWidget() : &win;
    QTest::keyClicks(to, word);
  }
  // The `cls` window `act` opens over `win`, handed to `look` once its reveal has run, then closed.
  static void withDialog(MainWindow& win, QAction* act, const char* cls, std::function<void(QWidget*)> look) {
    QTimer::singleShot(900, &win, [look, cls] {
      for (QWidget* top : QApplication::topLevelWidgets())
        if (top->isVisible() && top->inherits(cls)) {
          look(top);
          static_cast<QDialog*>(top)->reject();
        }
    });
    act->trigger();
  }
  static void withSettings(MainWindow& win, std::function<void(QWidget*)> look) {
    withDialog(win, win.acts.settings, "stencil::gui::SettingsDialog", std::move(look));
  }
  // Whatever window `act` opens over `win`, photographed once its reveal has run, then closed.
  static void grabOpened(MainWindow& win, QAction* act, const QString& path) {
    QTimer::singleShot(900, &win, [&win, path] {
      for (QWidget* top : QApplication::topLevelWidgets())
        if (top != &win && top->isVisible() && top->isWindow() && top->width() > 120 && !top->inherits("QMenu")) {
          top->grab().save(path);
          if (auto* d = qobject_cast<QDialog*>(top)) d->reject(); else top->close();
          return;
        }
    });
    act->trigger();
    QTest::qWait(1600);
  }
  static void grabDialog(MainWindow& win, QAction* act, const char* cls, const QString& path) {
    withDialog(win, act, cls, [path](QWidget* top) { top->grab().save(path); });
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }
  void cleanup() {
    if (support::isRetrowave()) { support::setSkin(support::Skin::DEFAULT); support::applyRetrowaveLook(false); }
    support::clearMotionOverride();
    support::clearForcedDark();
  }

  // A control scrolled out of the settings list lights nothing: its tile and glow once showed through the footer.
  void scrolledOutControlsLightNothing() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    type(win, QStringLiteral("retrowave"));
    QTest::qWait(600);
    QVERIFY(support::isRetrowave());
    bool looked = false;
    withSettings(win, [&looked](QWidget* top) {
      QPushButton* reset = nullptr;
      for (QPushButton* b : top->findChildren<QPushButton*>())
        if (b->text() == QStringLiteral("Reset All")) reset = b;
      QVERIFY(reset);
      const QImage shot = top->grab().toImage();
      const QPoint at = reset->mapTo(top, QPoint(0, reset->height() / 2)) - QPoint(40, 0);
      const QPoint ground = QPoint(at.x(), reset->mapTo(top, QPoint(0, 0)).y() - 6);
      const double dpr = shot.devicePixelRatio();
      const QColor a = shot.pixelColor(at * dpr), b = shot.pixelColor(ground * dpr);
      const int diff = qAbs(a.red() - b.red()) + qAbs(a.green() - b.green()) + qAbs(a.blue() - b.blue());
      QVERIFY2(diff < 24, qPrintable(QStringLiteral("footer beside Reset All %1 vs its ground %2").arg(a.name(), b.name())));
      looked = true;
    });
    QVERIFY(looked);
    type(win, QStringLiteral("retrowave"));
  }

  // A popover and a side-by-side window have no backdrop to light them: each wears its own halo, lit past its edge.
  void popoverAndSideBySideWindowWearTheirLight() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    type(win, QStringLiteral("retrowave"));
    QTest::qWait(600);
    QVERIFY(support::isRetrowave());
    const auto lit = [](QWidget* halo, QWidget* box) {
      const QImage img = halo->grab().toImage();
      const double dpr = img.devicePixelRatio();
      return img.pixelColor((QPointF(halo->width() / 2.0, (halo->height() - box->height()) / 2.0 - 4) * dpr).toPoint()).alpha() > 0;
    };
    for (auto it = win.pop.buttons.cbegin(); it != win.pop.buttons.cend(); ++it)
      if (it.value() == win.acts.projects) win.pop.anchor = static_cast<QWidget*>(it.key());
    QVERIFY(win.pop.anchor);
    bool popLit = false;
    QTimer::singleShot(900, &win, [&] {
      QWidget* overlay = win.findChild<QWidget*>(QStringLiteral("popoverOverlay"));
      QWidget* halo = win.findChild<QWidget*>(QStringLiteral("popoverHalo"));
      popLit = overlay && halo && halo->isVisible() && lit(halo, overlay);
      if (win.pop.active) win.pop.active->reject();
    });
    win.acts.projects->trigger();
    QVERIFY2(popLit, "the projects popover has no light round it");
    QTRY_VERIFY(win.findChildren<QWidget*>(QStringLiteral("popoverHalo")).isEmpty());
    support::setMultiWindow(true);
    const auto single = qScopeGuard([] { support::setMultiWindow(false); });
    bool winLit = false;
    withDialog(win, win.acts.projects, "stencil::gui::ProjectsDialog", [&](QWidget* top) {
      QWidget* halo = top->findChild<QWidget*>(QStringLiteral("windowHalo"), Qt::FindDirectChildrenOnly);
      winLit = halo && halo->isVisible() && halo->isWindow() && lit(halo, top);
    });
    QTRY_VERIFY2(winLit, "the side-by-side projects window has no light round it");
    type(win, QStringLiteral("retrowave"));
  }

  // Opt-in pictures for comparing the skin with the browser's (STENCIL_GUI_SHOTS=<dir>).
  void picturesForTheBrowserComparison() {
    const QString dir = QString::fromLocal8Bit(qgetenv("STENCIL_GUI_SHOTS"));
    if (dir.isEmpty()) QSKIP("STENCIL_GUI_SHOTS unset");
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    win.resize(1000, 620);   // the browser comparison's viewport
    type(win, QStringLiteral("retrowave"));
    QTest::qWait(1500);
    win.grab().save(dir + "/d-main.png");
    stencil::gui::themedIcon("more", QColor("#ab4cff"), 15).pixmap(QSize(15, 15), 4).save(dir + "/d-more-glyph.png");
    if (win.acts.toolbars) {   // the header with the controls folded away
      win.acts.toolbars->trigger();
      QTest::qWait(900);
      win.grab(QRect(0, 0, win.width(), 140)).save(dir + "/d-header-folded.png");
      win.acts.toolbars->trigger();
      QTest::qWait(900);
    }
    if (win.chatDock) {   // the docked chat, its suggestions up
      win.chatDock->show();
      win.chatDock->appendUnreachable(QStringLiteral("Anthropic API (Claude): no API key for this session."), QStringLiteral("hi"));
      QTest::qWait(600);
      for (QToolButton* b : win.chatDock->findChildren<QToolButton*>())
        if (b->property("chatMoreCard").isValid()) { b->show(); QTest::qWait(100); b->grab().save(dir + "/d-chat-more.png"); }
      win.grab().save(dir + "/d-chat.png");
      win.chatDock->hide();
      QTest::qWait(300);
    }
    for (const char* name : {"chatMoreMenu", "chatMenuMoreMenu"})
      if (auto* m = win.findChild<QMenu*>(QLatin1String(name))) {
        m->popup(win.mapToGlobal(QPoint(300, 300)));
        QTest::qWait(400);
        m->setActiveAction(m->actions().value(1));
        QTest::qWait(100);
        m->grab().save(dir + "/d-" + name + ".png");
        m->hide();
      }
    QEvent enter(QEvent::Enter);   // the hovered mark, its light fully up
    QApplication::sendEvent(win.tools.logoBtn, &enter);
    QTest::qWait(400);
    win.grab(QRect(win.tools.logoBtn->mapTo(&win, QPoint(-40, -40)), QSize(200, 120))).save(dir + "/d-logo-hover.png");
    QEvent leave(QEvent::Leave);
    QApplication::sendEvent(win.tools.logoBtn, &leave);
    grabDialog(win, win.acts.settings, "stencil::gui::SettingsDialog", dir + "/d-settings.png");
    grabDialog(win, win.acts.projects, "stencil::gui::ProjectsDialog", dir + "/d-projects.png");
    grabDialog(win, win.acts.pair, "stencil::gui::PairDialog", dir + "/d-pair.png");
    if (qEnvironmentVariableIsSet("STENCIL_GUI_SHOTS_ALL"))
      for (const auto& [act, name] : std::vector<std::pair<QAction*, QString>>{
               {win.acts.open, "open"}, {win.acts.connect, "connect"}, {win.acts.keywords, "keywords"},
               {win.acts.description, "description"}, {win.acts.links, "links"}, {win.acts.info, "info"},
               {win.acts.shortcuts, "shortcuts"}, {win.acts.assistantSettings, "assistant"}, {win.acts.crop, "crop"},
               {win.acts.console, "console"}, {win.acts.accent, "accent"}})
        if (act) grabOpened(win, act, dir + "/d-" + name + ".png");
    withDialog(win, win.acts.pair, "stencil::gui::PairDialog", [&win, dir](QWidget*) { win.grab().save(dir + "/d-behind.png"); });
    win.overlays.tooltip->setTable({{"Coordinate", "X", "Y"},
                                    {{"Pixel", "479", "41"}, {"Page (in)", "7.74", "0.66"}, {"To edge (in)", "8.80", "11.03"}}});
    win.overlays.tooltip->showAt(win.mapToGlobal(QPoint(300, 520)));
    QTest::qWait(900);
    win.overlays.tooltip->grab().save(dir + "/d-tooltip.png");
    win.overlays.tooltip->dismiss();
    win.tools.allowFormulas->setChecked(true);
    QTest::qWait(1500);
    win.grab().save(dir + "/d-formula.png");
    win.tools.allowFormulas->setChecked(false);
    QTest::qWait(900);
    win.parts.theme.toggleTheme();
    QTest::qWait(900);
    win.grab().save(dir + "/d-main-light.png");
    type(win, QStringLiteral("retrowave"));
  }
};

QTEST_MAIN(MainWindowGuiTest)
#include "MainWindow.retrowaveWindows.gui.moc"
